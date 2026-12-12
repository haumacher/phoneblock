import 'package:flutter/material.dart';
import 'package:flutter_localizations/flutter_localizations.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_models.dart';
import 'package:phoneblock_mobile/l10n/app_localizations.dart';
import 'package:phoneblock_mobile/state.dart';
import 'package:phoneblock_mobile/storage.dart';
import 'package:phoneblock_mobile/unknown_call_actions.dart';

/// Issue #831: inline buttons "report as SPAM" and "add contact" on unknown
/// calls. All numbers are synthetic.
void main() {
  ScreenedCall call({
    String phoneNumber = '+49301234567',
    bool wasBlocked = false,
    int votes = 0,
    int votesWildcard = 0,
    Rating? rating,
    String? label,
    bool isHiddenNumber = false,
    bool isPersonallyBlocked = false,
    CallSource source = CallSource.fritzbox,
  }) =>
      ScreenedCall(
        phoneNumber: phoneNumber,
        timestamp: DateTime.fromMillisecondsSinceEpoch(1795000000000),
        wasBlocked: wasBlocked,
        votes: votes,
        votesWildcard: votesWildcard,
        rating: rating,
        label: label,
        isHiddenNumber: isHiddenNumber,
        isPersonallyBlocked: isPersonallyBlocked,
        source: source,
      );

  UnknownCallActions actions(ScreenedCall c,
          {FritzBoxConnectionState state = FritzBoxConnectionState.connected}) =>
      unknownCallActions(c,
          minVotes: 4, blockRanges: true, minRangeVotes: 10, fritzboxState: state);

  const both = UnknownCallActions(reportSpam: true, addContact: ContactTarget.fritzbox);
  const spamOnly = UnknownCallActions(reportSpam: true);

  group('unknownCallActions', () {
    test('unknown Fritz!Box call, box connected: spam + Fritz!Box contact', () {
      expect(actions(call()), both);
    });

    test('Fritz!Box call showing the number as the box sent it: still unknown', () {
      expect(actions(call(label: '0301234567')), both);
    });

    test('call from a contact: no buttons, nothing to report', () {
      expect(actions(call(label: 'Max Muster')), UnknownCallActions.none);
      expect(actions(call(source: CallSource.mobile, label: 'Max Muster')),
          UnknownCallActions.none);
      // Even with spam indicators below the threshold ("SPAM ?").
      expect(actions(call(label: 'Max Muster', votes: 1)), UnknownCallActions.none);
    });

    test('contact detection', () {
      expect(isContactCall(call(label: 'Max Muster')), isTrue);
      expect(isContactCall(call(label: '(DE) 030 1234567')), isFalse);
      expect(isContactCall(call(label: '(US, CA, AG) 212 5550100')), isFalse);
      expect(isContactCall(call(label: '0301234567')), isFalse);
      expect(isContactCall(call(label: null)), isFalse);
    });

    test('unknown mobile call: spam + Android contact', () {
      expect(
          actions(call(source: CallSource.mobile, label: '(DE) 030 1234567')),
          const UnknownCallActions(reportSpam: true, addContact: ContactTarget.android));
    });

    test('Fritz!Box call, box not configured: Android contact', () {
      expect(actions(call(), state: FritzBoxConnectionState.notConfigured),
          const UnknownCallActions(reportSpam: true, addContact: ContactTarget.android));
    });

    test('Fritz!Box call, box configured but offline: Fritz!Box contact (tap reports offline)', () {
      expect(actions(call(), state: FritzBoxConnectionState.offline), both);
    });

    test('blocked call: none', () {
      expect(actions(call(wasBlocked: true, votes: 10)), UnknownCallActions.none);
      expect(actions(call(wasBlocked: true)), UnknownCallActions.none);
    });

    test('meets the blocking threshold: none', () {
      expect(actions(call(votes: 4)), UnknownCallActions.none);
      expect(actions(call(votesWildcard: 10)), UnknownCallActions.none);
    });

    test('personally blocked: none', () {
      expect(actions(call(isPersonallyBlocked: true)), UnknownCallActions.none);
    });

    test('"SPAM ?" (votes below threshold): both', () {
      expect(actions(call(votes: 2, rating: Rating.pING)), both);
      expect(actions(call(votesWildcard: 3)), both);
    });

    test('hidden number: none', () {
      expect(actions(call(phoneNumber: '', isHiddenNumber: true)), UnknownCallActions.none);
    });

    test('reported as legitimate: none', () {
      expect(actions(call(rating: Rating.aLEGITIMATE)), UnknownCallActions.none);
    });
  });

  group('isContactName', () {
    test('numbers are no names', () {
      expect(isContactName(null), isFalse);
      expect(isContactName('0301234567'), isFalse);
      expect(isContactName('(DE) 030 1234567'), isFalse);
      expect(isContactName('+49 151 23456789'), isFalse);
    });

    test('names', () {
      expect(isContactName('Max Muster'), isTrue);
      expect(isContactName('Μαρία'), isTrue);
      expect(isContactName('(DE) Praxis'), isTrue);
    });
  });

  group('button row', () {
    Future<void> pumpRow(WidgetTester tester, Locale locale, UnknownCallActions actions) async {
      tester.view.physicalSize = const Size(320, 640);
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.reset);

      await tester.pumpWidget(MaterialApp(
        locale: locale,
        localizationsDelegates: const [
          AppLocalizations.delegate,
          GlobalMaterialLocalizations.delegate,
          GlobalWidgetsLocalizations.delegate,
          GlobalCupertinoLocalizations.delegate,
        ],
        supportedLocales: AppLocalizations.supportedLocales,
        home: Scaffold(
          body: ListView(
            children: [
              // The call list card: margin 8, ListTile with avatar.
              Card(
                margin: const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
                child: ListTile(
                  leading: const CircleAvatar(child: Icon(Icons.phone)),
                  title: const Text('+49301234567'),
                  subtitle: Column(
                    crossAxisAlignment: CrossAxisAlignment.start,
                    children: [
                      const Text('Berlin'),
                      UnknownCallButtons(
                        actions: actions,
                        onReportSpam: () {},
                        onAddContact: () {},
                      ),
                    ],
                  ),
                ),
              ),
            ],
          ),
        ),
      ));
      await tester.pumpAndSettle();
    }

    for (final lang in ['de', 'en', 'el']) {
      testWidgets('fits 320 dp in $lang', (tester) async {
        await pumpRow(tester, Locale(lang), both);
        expect(tester.takeException(), isNull);
        final l10n = lookupAppLocalizations(Locale(lang));
        expect(find.text(l10n.reportAsSpam), findsOneWidget);
        expect(find.text(l10n.addContact), findsOneWidget);
      });
    }

    testWidgets('spam only for a named call', (tester) async {
      await pumpRow(tester, const Locale('en'), spamOnly);
      final l10n = lookupAppLocalizations(const Locale('en'));
      expect(find.text(l10n.reportAsSpam), findsOneWidget);
      expect(find.text(l10n.addContact), findsNothing);
    });

    testWidgets('taps reach the callbacks', (tester) async {
      var spam = 0;
      var contact = 0;
      tester.view.physicalSize = const Size(320, 640);
      tester.view.devicePixelRatio = 1;
      addTearDown(tester.view.reset);
      await tester.pumpWidget(MaterialApp(
        localizationsDelegates: AppLocalizations.localizationsDelegates,
        supportedLocales: AppLocalizations.supportedLocales,
        locale: const Locale('en'),
        home: Scaffold(
          body: UnknownCallButtons(
            actions: both,
            onReportSpam: () => spam++,
            onAddContact: () => contact++,
          ),
        ),
      ));
      await tester.pumpAndSettle();
      final l10n = lookupAppLocalizations(const Locale('en'));
      await tester.tap(find.text(l10n.reportAsSpam));
      await tester.tap(find.text(l10n.addContact));
      expect((spam, contact), (1, 1));
    });
  });
}
