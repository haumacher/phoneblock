import 'package:flutter/material.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_models.dart';
import 'package:phoneblock_mobile/l10n/l10n_extensions.dart';
import 'package:phoneblock_mobile/state.dart';
import 'package:phoneblock_mobile/storage.dart';

/// Where "add contact" writes the contact for a call (issue #831).
enum ContactTarget {
  /// A phonebook of the Fritz!Box (dialog in the app).
  fritzbox,

  /// The phone's contacts (Android's "new contact" screen).
  android,
}

/// The inline buttons a call list entry offers (issue #831).
class UnknownCallActions {
  /// No inline buttons.
  static const none = UnknownCallActions(reportSpam: false);

  /// Whether "report as SPAM" is offered.
  final bool reportSpam;

  /// Where "add contact" writes to, null if it is not offered.
  final ContactTarget? addContact;

  const UnknownCallActions({required this.reportSpam, this.addContact});

  /// Whether any button is offered.
  bool get isEmpty => !reportSpam && addContact == null;

  @override
  bool operator ==(Object other) =>
      other is UnknownCallActions &&
      other.reportSpam == reportSpam &&
      other.addContact == addContact;

  @override
  int get hashCode => Object.hash(reportSpam, addContact);

  @override
  String toString() =>
      'UnknownCallActions(reportSpam: $reportSpam, addContact: $addContact)';
}

/// Whether [call] meets the user's blocking criteria.
bool callShouldBeBlocked(
  ScreenedCall call, {
  required int minVotes,
  required bool blockRanges,
  required int minRangeVotes,
}) =>
    call.wasBlocked ||
    call.isPersonallyBlocked ||
    call.votes >= minVotes ||
    (blockRanges && call.votesWildcard >= minRangeVotes);

/// Whether [label] is a name (of a contact) rather than a formatted number
/// such as `(DE) 030 12345678` or the number as the Fritz!Box showed it.
///
/// The server's label lists every country sharing the dialling code, e.g.
/// `(US, CA, AG) 212 5550100` for +1.
bool isContactName(String? label) {
  if (label == null) return false;
  final withoutCountry =
      label.replaceFirst(RegExp(r'^\s*\([A-Z]{2}(?:\s*,\s*[A-Z]{2})*\)\s*'), '');
  return RegExp(r'\p{L}', unicode: true).hasMatch(withoutCountry);
}

/// Whether [call] came from a contact: its label is a name, from the
/// Fritz!Box phonebook or entered with "add contact". A contact is known, so
/// neither "report as SPAM" nor "report as legitimate" applies to it.
bool isContactCall(ScreenedCall call) => call.hasNumber && isContactName(call.label);

/// The inline buttons for [call] in the call list.
///
/// Only unknown calls get buttons: with a number, not blocked, not meeting
/// the blocking criteria and not reported as legitimate. A possible SPAM
/// ("SPAM ?") counts as unknown. A call from a contact gets no buttons. A
/// Fritz!Box call gets a Fritz!Box contact as long
/// as a Fritz!Box is configured (if it is not reachable, the tap says so);
/// all other calls get an Android contact.
UnknownCallActions unknownCallActions(
  ScreenedCall call, {
  required int minVotes,
  required bool blockRanges,
  required int minRangeVotes,
  required FritzBoxConnectionState fritzboxState,
}) {
  if (!call.hasNumber) return UnknownCallActions.none;
  if (callShouldBeBlocked(call,
      minVotes: minVotes, blockRanges: blockRanges, minRangeVotes: minRangeVotes)) {
    return UnknownCallActions.none;
  }
  if (call.rating == Rating.aLEGITIMATE) return UnknownCallActions.none;

  if (isContactCall(call)) return UnknownCallActions.none;
  final target = call.source == CallSource.fritzbox &&
          fritzboxState != FritzBoxConnectionState.notConfigured
      ? ContactTarget.fritzbox
      : ContactTarget.android;
  return UnknownCallActions(reportSpam: true, addContact: target);
}

/// The compact button row of an unknown call in the call list.
class UnknownCallButtons extends StatelessWidget {
  /// Which buttons to show.
  final UnknownCallActions actions;

  /// Called by "report as SPAM".
  final VoidCallback onReportSpam;

  /// Called by "add contact".
  final VoidCallback onAddContact;

  const UnknownCallButtons({
    super.key,
    required this.actions,
    required this.onReportSpam,
    required this.onAddContact,
  });

  @override
  Widget build(BuildContext context) {
    final style = TextButton.styleFrom(
      visualDensity: VisualDensity.compact,
      tapTargetSize: MaterialTapTargetSize.shrinkWrap,
      padding: const EdgeInsets.symmetric(horizontal: 8),
      minimumSize: const Size(0, 32),
      textStyle: const TextStyle(fontSize: 13),
    );
    return Wrap(
      spacing: 4,
      children: [
        if (actions.reportSpam)
          TextButton.icon(
            style: style.copyWith(
                foregroundColor: const WidgetStatePropertyAll(Colors.orange)),
            onPressed: onReportSpam,
            icon: const Icon(Icons.report, size: 18),
            label: Text(context.l10n.reportAsSpam),
          ),
        if (actions.addContact != null)
          TextButton.icon(
            style: style,
            onPressed: onAddContact,
            icon: const Icon(Icons.person_add_alt_1, size: 18),
            label: Text(context.l10n.addContact),
          ),
      ],
    );
  }
}
