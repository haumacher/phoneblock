import 'package:fritz_tr064/fritz_tr064.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_rights.dart';
import 'package:xml/xml.dart';

/// Adding a caller to a Fritz!Box phonebook (issue #831).
///
/// Same rules as the dongle (`tr064_phonebook_list` / `tr064_phonebook_add`
/// in `phoneblock-dongle/firmware/main/tr064.c`): a phonebook that mirrors an
/// online address book (CardDAV, Google - including the PhoneBlock
/// blocklist) is read-only, and if the online address books cannot be read,
/// no phonebook is offered at all rather than one that might be the wrong
/// one.

/// UPnP error code with which the Fritz!Box refuses a write to a phonebook
/// that mirrors an online address book.
const int upnpPhonebookReadOnly = 713;

/// Longest contact name the dongle accepts (`TR064_CONTACT_NAME_CAP` - 1).
const int maxContactNameLength = 47;

/// Type of a phone number in a Fritz!Box contact, with its wire value.
enum ContactNumberType {
  /// Private landline.
  home('home'),

  /// Mobile phone.
  mobile('mobile'),

  /// Business landline.
  work('work'),

  /// Private fax.
  faxHome('fax_home'),

  /// Business fax.
  faxWork('fax_work');

  /// The value of the `type` attribute of the `<number>` element.
  final String wireValue;

  const ContactNumberType(this.wireValue);
}

/// A phonebook of the Fritz!Box as offered in the phonebook picker.
class PhonebookChoice {
  /// Phonebook ID (not stable across adding/removing phonebooks).
  final int id;

  /// Name of the phonebook, empty if it could not be read.
  final String name;

  /// Whether contacts may be written to it: false for books that mirror an
  /// online address book and for books whose name could not be read.
  final bool writable;

  const PhonebookChoice(this.id, this.name, {required this.writable});

  @override
  String toString() => 'PhonebookChoice($id, $name, writable: $writable)';
}

/// The phonebooks of the Fritz!Box could not be told apart into writable and
/// synchronized ones.
class PhonebookListUnavailableException implements Exception {
  final Object cause;

  PhonebookListUnavailableException(this.cause);

  @override
  String toString() => 'Fritz!Box phonebook list unavailable: $cause';
}

/// Classifies the phonebooks [books] (ID and name, null if the name could
/// not be read) given the names of all online address books
/// [onlineBookNames].
///
/// A book is writable if its name is known and is not the name of an online
/// address book: the Fritz!Box offers no other link between a phonebook ID
/// and the online address book it mirrors.
List<PhonebookChoice> classifyPhonebooks(
    List<(int, String?)> books, Iterable<String> onlineBookNames) {
  final synced = onlineBookNames.where((n) => n.isNotEmpty).toSet();
  return [
    for (final (id, name) in books)
      PhonebookChoice(
        id,
        name ?? '',
        writable: name != null && name.isNotEmpty && !synced.contains(name),
      ),
  ];
}

/// Reads all phonebooks of the Fritz!Box and which of them are writable.
///
/// Throws [PhonebookListUnavailableException] if the phonebook list or any of
/// the online address books cannot be read: without them every phonebook
/// would look writable, including the CardDAV blocklist. A refusal for
/// missing rights is passed on unchanged (see [isInsufficientRights]).
Future<List<PhonebookChoice>> readPhonebookChoices(OnTelService onTel) async {
  Future<T> strict<T>(Future<T> Function() action) async {
    try {
      return await action();
    } catch (e) {
      if (isInsufficientRights(e)) rethrow;
      throw PhonebookListUnavailableException(e);
    }
  }

  final ids = await strict(onTel.getPhonebookList);

  final books = <(int, String?)>[];
  for (final id in ids) {
    String? name;
    try {
      name = (await onTel.getPhonebook(id)).name;
    } catch (e) {
      if (isInsufficientRights(e)) rethrow;
      // Listed but not writable: the user sees that it exists.
      name = null;
    }
    books.add((id, name));
  }

  final onlineCount = await strict(onTel.getNumberOfEntries);
  final onlineNames = <String>[];
  // Online address books are indexed separately, 1-based.
  for (var index = 1; index <= onlineCount; index++) {
    final info = await strict(() => onTel.getInfoByIndex(index));
    onlineNames.add(info.name);
  }

  return classifyPhonebooks(books, onlineNames);
}

/// The contact document for `SetPhonebookEntryUID` (argument
/// `NewPhonebookEntryData`), before the SOAP layer escapes it as argument.
///
/// Matches the dongle's `tr064_build_contact_arg`, which is verified against
/// real Fritz!Boxes: wrapped in `<Envelope>`, VIP as category 1, the number
/// with `prio="1"`. Built here rather than with [PhonebookEntry.toXml], which
/// writes a bare `<contact>` and cannot express the fax number types.
String buildContactXml({
  required String name,
  required String number,
  required ContactNumberType type,
  required bool vip,
}) {
  final builder = XmlBuilder();
  builder.declaration(encoding: 'utf-8');
  builder.element('Envelope', nest: () {
    builder.element('contact', nest: () {
      builder.element('category', nest: vip ? '1' : '0');
      builder.element('person', nest: () {
        builder.element('realName', nest: name);
      });
      builder.element('telephony', nest: () {
        builder.element('number',
            attributes: {'type': type.wireValue, 'prio': '1', 'id': '0'},
            nest: number);
      });
    });
  });
  return builder.buildDocument().toXmlString();
}

/// The number to write into a Fritz!Box contact for a call: the number as
/// the Fritz!Box showed it ([label], if it is a plain number), otherwise the
/// stored international form.
String contactNumber(String phoneNumber, String? label) {
  if (label != null && RegExp(r'^\+?[0-9]{3,31}$').hasMatch(label)) {
    return label;
  }
  return phoneNumber;
}

/// Outcome of [writeContact].
enum ContactWriteStatus {
  /// The contact was written.
  written,

  /// The stored phonebook is gone or now has another name; pick again.
  moved,

  /// The phonebook mirrors an online address book (error 713); pick another.
  notWritable,
}

/// Writes a contact to the phonebook [phonebookId] of the Fritz!Box.
///
/// If [expectedName] is given (a phonebook remembered from an earlier pick),
/// the book is first checked to still carry that name, since phonebook IDs
/// are reassigned when phonebooks are added or removed.
///
/// Errors other than the ones mapped to [ContactWriteStatus] are thrown.
Future<ContactWriteStatus> writeContact(
  OnTelService onTel, {
  required int phonebookId,
  String? expectedName,
  required String name,
  required String number,
  required ContactNumberType type,
  required bool vip,
}) async {
  if (expectedName != null) {
    String actualName;
    try {
      actualName = (await onTel.getPhonebook(phonebookId)).name;
    } on SoapFaultException catch (e) {
      if (isInsufficientRights(e)) rethrow;
      return ContactWriteStatus.moved;
    }
    if (actualName != expectedName) return ContactWriteStatus.moved;
  }

  try {
    await onTel.call('SetPhonebookEntryUID', {
      'NewPhonebookID': phonebookId.toString(),
      'NewPhonebookEntryData':
          buildContactXml(name: name, number: number, type: type, vip: vip),
    });
  } on SoapFaultException catch (e) {
    if (upnpErrorCode(e) == upnpPhonebookReadOnly) {
      return ContactWriteStatus.notWritable;
    }
    rethrow;
  }
  return ContactWriteStatus.written;
}

/// Access to the phonebooks of the Fritz!Box for the "add contact" dialog.
abstract class PhonebookContactWriter {
  /// See [readPhonebookChoices].
  Future<List<PhonebookChoice>> loadPhonebooks();

  /// See [writeContact].
  Future<ContactWriteStatus> addContact({
    required int phonebookId,
    String? expectedName,
    required String name,
    required String number,
    required ContactNumberType type,
    required bool vip,
  });
}
