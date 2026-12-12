import 'package:flutter_test/flutter_test.dart';
import 'package:fritz_tr064/fritz_tr064.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_contact.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_rights.dart';
import 'package:xml/xml.dart';

import 'support/fake_fritzbox.dart';

/// Issue #831: adding a caller to a Fritz!Box phonebook, same rules as the
/// dongle's `tr064_phonebook_list` / `tr064_phonebook_add`. All numbers and
/// names are synthetic.
void main() {
  const blocklistBook = 'PhoneBlock';

  group('classifyPhonebooks', () {
    test('books named like an online address book are read-only', () {
      final books = classifyPhonebooks(
        [(0, 'Telefonbuch'), (1, blocklistBook), (2, 'Google Kontakte'), (3, 'Familie')],
        [blocklistBook, 'Google Kontakte'],
      );
      expect(books.map((b) => (b.id, b.name, b.writable)), [
        (0, 'Telefonbuch', true),
        (1, blocklistBook, false),
        (2, 'Google Kontakte', false),
        (3, 'Familie', true),
      ]);
    });

    test('a book with an empty or unreadable name is not writable', () {
      final books = classifyPhonebooks([(0, ''), (1, null), (2, 'Telefonbuch')], ['']);
      expect(books.map((b) => b.writable), [false, false, true]);
      expect(books[1].name, '');
    });
  });

  group('readPhonebookChoices', () {
    Map<String, Object Function(Map<String, String>)> box({
      Object Function(Map<String, String>)? numberOfEntries,
      Object Function(Map<String, String>)? infoByIndex,
    }) {
      const names = {'0': 'Telefonbuch', '1': blocklistBook, '2': 'Familie'};
      return {
        'GetPhonebookList': (_) => {'NewPhonebookList': '0,1,2'},
        'GetPhonebook': (a) => {
              'NewPhonebookName': names[a['NewPhonebookID']]!,
              'NewPhonebookURL': '',
              'NewPhonebookExtraID': '',
            },
        'GetNumberOfEntries': numberOfEntries ?? (_) => {'NewOnTelNumberOfEntries': '1'},
        'GetInfoByIndex': infoByIndex ??
            (_) => {
                  'NewEnable': '1',
                  'NewStatus': '0',
                  'NewUrl': 'https://phoneblock.net/phoneblock/contacts/',
                  'NewServiceId': '',
                  'NewUsername': 'pb',
                  'NewName': blocklistBook,
                  'NewLastConnect': '',
                },
      };
    }

    test('the PhoneBlock CardDAV book is read-only', () async {
      final fake = FakeFritzBox(box());
      final books = await fake.run((c) => readPhonebookChoices(c.onTel()!));
      expect(books.map((b) => (b.id, b.name, b.writable)), [
        (0, 'Telefonbuch', true),
        (1, blocklistBook, false),
        (2, 'Familie', true),
      ]);
    });

    test('online list unreadable: error, not "all writable"', () async {
      final fake = FakeFritzBox(
          box(numberOfEntries: (_) => const SoapFault(501, 'Action Failed')));
      final error = await captureError(
          () => fake.run((c) => readPhonebookChoices(c.onTel()!)));
      expect(error, isA<PhonebookListUnavailableException>());
    });

    test('one online book unreadable: error', () async {
      final fake = FakeFritzBox(
          box(infoByIndex: (_) => const SoapFault(501, 'Action Failed')));
      final error = await captureError(
          () => fake.run((c) => readPhonebookChoices(c.onTel()!)));
      expect(error, isA<PhonebookListUnavailableException>());
    });

    test('missing rights are reported as such', () async {
      final fake = FakeFritzBox(
          {'GetPhonebookList': (_) => const SoapFault(606, 'Action Not Authorized')});
      final error = await captureError(
          () => fake.run((c) => readPhonebookChoices(c.onTel()!)));
      expect(isInsufficientRights(error!), isTrue);
    });
  });

  group('writeContact', () {
    /// The contact XML the box received, after the SOAP layer's escaping.
    XmlElement written(List<Map<String, String>> calls) {
      expect(calls, hasLength(1));
      expect(calls.single['NewPhonebookID'], '2');
      return XmlDocument.parse(calls.single['NewPhonebookEntryData']!)
          .rootElement;
    }

    test('payload: name, number, type, VIP', () async {
      final calls = <Map<String, String>>[];
      final fake = FakeFritzBox({
        'SetPhonebookEntryUID': (a) {
          calls.add(a);
          return {'NewPhonebookEntryUniqueID': '17'};
        },
      });
      final status = await fake.run((c) => writeContact(c.onTel()!,
          phonebookId: 2,
          name: 'Max Muster',
          number: '0301234567',
          type: ContactNumberType.mobile,
          vip: true));
      expect(status, ContactWriteStatus.written);

      final envelope = written(calls);
      expect(envelope.name.local, 'Envelope');
      final contact = envelope.getElement('contact')!;
      expect(contact.getElement('category')!.innerText, '1');
      expect(contact.getElement('person')!.getElement('realName')!.innerText, 'Max Muster');
      final number = contact.getElement('telephony')!.getElement('number')!;
      expect(number.innerText, '0301234567');
      expect(number.getAttribute('type'), 'mobile');
      expect(number.getAttribute('prio'), '1');
      expect(fake.actionCalls, ['SetPhonebookEntryUID'],
          reason: 'no name check without a remembered book');
    });

    test('a name with XML metacharacters survives', () async {
      final calls = <Map<String, String>>[];
      final fake = FakeFritzBox({
        'SetPhonebookEntryUID': (a) {
          calls.add(a);
          return {'NewPhonebookEntryUniqueID': '18'};
        },
      });
      await fake.run((c) => writeContact(c.onTel()!,
          phonebookId: 2,
          name: 'A & B <C>',
          number: '015123456789',
          type: ContactNumberType.faxWork,
          vip: false));
      final contact = written(calls).getElement('contact')!;
      expect(contact.getElement('person')!.getElement('realName')!.innerText, 'A & B <C>');
      expect(contact.getElement('category')!.innerText, '0');
      expect(contact.getElement('telephony')!.getElement('number')!.getAttribute('type'),
          'fax_work');
    });

    test('the document escapes metacharacters of the name and matches the dongle\'s shape', () {
      final xml = buildContactXml(
          name: 'A & B <C>', number: '0301234567', type: ContactNumberType.home, vip: false);
      // XML needs no escaped '>' in text; '&' and '<' must be escaped.
      expect(xml, contains('<realName>A &amp; B &lt;C></realName>'));
      expect(xml, startsWith('<?xml version="1.0" encoding="utf-8"?><Envelope><contact>'));
    });

    test('713: read-only phonebook', () async {
      final fake = FakeFritzBox({
        'SetPhonebookEntryUID': (_) => const SoapFault(713, 'Invalid array index'),
      });
      final status = await fake.run((c) => writeContact(c.onTel()!,
          phonebookId: 1,
          name: 'Max Muster',
          number: '0301234567',
          type: ContactNumberType.home,
          vip: false));
      expect(status, ContactWriteStatus.notWritable);
    });

    test('remembered book renamed: moved, nothing written', () async {
      final fake = FakeFritzBox({
        'GetPhonebook': (_) => {'NewPhonebookName': 'Familie'},
        'SetPhonebookEntryUID': (_) => {'NewPhonebookEntryUniqueID': '1'},
      });
      final status = await fake.run((c) => writeContact(c.onTel()!,
          phonebookId: 0,
          expectedName: 'Telefonbuch',
          name: 'Max Muster',
          number: '0301234567',
          type: ContactNumberType.home,
          vip: false));
      expect(status, ContactWriteStatus.moved);
      expect(fake.actionCalls, ['GetPhonebook']);
    });

    test('remembered book gone: moved', () async {
      final fake = FakeFritzBox({
        'GetPhonebook': (_) => const SoapFault(713, 'Invalid array index'),
      });
      final status = await fake.run((c) => writeContact(c.onTel()!,
          phonebookId: 5,
          expectedName: 'Telefonbuch',
          name: 'Max Muster',
          number: '0301234567',
          type: ContactNumberType.home,
          vip: false));
      expect(status, ContactWriteStatus.moved);
    });

    test('remembered book unchanged: written', () async {
      final fake = FakeFritzBox({
        'GetPhonebook': (_) => {'NewPhonebookName': 'Telefonbuch'},
        'SetPhonebookEntryUID': (_) => {'NewPhonebookEntryUniqueID': '1'},
      });
      final status = await fake.run((c) => writeContact(c.onTel()!,
          phonebookId: 0,
          expectedName: 'Telefonbuch',
          name: 'Max Muster',
          number: '0301234567',
          type: ContactNumberType.home,
          vip: false));
      expect(status, ContactWriteStatus.written);
      expect(fake.actionCalls, ['GetPhonebook', 'SetPhonebookEntryUID']);
    });

    test('missing rights are passed on', () async {
      final fake = FakeFritzBox({
        'SetPhonebookEntryUID': (_) => const SoapFault(606, 'Action Not Authorized'),
      });
      final error = await captureError(() => fake.run((c) => writeContact(c.onTel()!,
          phonebookId: 0,
          name: 'Max Muster',
          number: '0301234567',
          type: ContactNumberType.home,
          vip: false)));
      expect(isInsufficientRights(error!), isTrue);
    });
  });

  group('contactNumber', () {
    test('prefers the number as the Fritz!Box showed it', () {
      expect(contactNumber('+49301234567', '0301234567'), '0301234567');
    });
    test('falls back to the stored number', () {
      expect(contactNumber('+49301234567', null), '+49301234567');
      expect(contactNumber('+49301234567', '(DE) 030 1234567'), '+49301234567');
    });
  });
}
