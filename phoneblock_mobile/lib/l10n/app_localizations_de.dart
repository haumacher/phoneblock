// ignore: unused_import
import 'package:intl/intl.dart' as intl;
import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for German (`de`).
class AppLocalizationsDe extends AppLocalizations {
  AppLocalizationsDe([String locale = 'de']) : super(locale);

  @override
  String get mailboxForwardingTitle => 'Mailbox bei blockierten Anrufen';

  @override
  String get mailboxForwardingSubtitle =>
      'Weiterleitung bei besetzt prüfen oder ändern';

  @override
  String get mailboxForwardingExplanation =>
      'PhoneBlock weist Anrufe von blockierten Nummern ab. Ihr Mobilfunknetz meldet dem Anrufer dann besetzt und leitet den Anruf möglicherweise an Ihre Mailbox weiter.';

  @override
  String get mailboxForwardingTradeoff =>
      'Wenn Sie nur die Weiterleitung bei besetzt ausschalten, bleiben die Weiterleitungen bei Nichtannahme und Nichterreichbarkeit unverändert. Auch Anrufer, deren Anruf Sie selbst abweisen, hören dann besetzt und erreichen nicht die Mailbox.';

  @override
  String get mailboxForwardingReminder =>
      'Prüfen Sie vor dem Abschalten den Status und notieren Sie die angezeigte Mailboxnummer. Sie können sie unten für das spätere Wiedereinschalten speichern. Die Schaltflächen öffnen die Telefon-App mit dem passenden Code; tippen Sie dort auf Anrufen.';

  @override
  String get mailboxCheckStatus => 'Status prüfen';

  @override
  String get mailboxDisableBusy => 'Mailbox bei besetzt abschalten';

  @override
  String get mailboxEnableBusy => 'Wieder einschalten (rückgängig)';

  @override
  String get mailboxFallbackTitle =>
      'Falls sich die Weiterleitung nicht wieder einschalten lässt';

  @override
  String get mailboxNumberHint => 'Mailboxnummer aus „Status prüfen“';

  @override
  String get mailboxNumberInvalid =>
      'Geben Sie nur Ziffern und optional ein führendes + ein.';

  @override
  String get mailboxEnableWithNumber => 'Mit Mailboxnummer einschalten';

  @override
  String get mailboxCarrierHint =>
      'Die Codes funktionieren in den meisten GSM- und LTE-Netzen. Manche Anbieter verwenden andere Codes. Fragen Sie gegebenenfalls bei Ihrem Anbieter nach.';

  @override
  String get mailboxSmsHint =>
      'Viele Anbieter erlauben außerdem, die SMS über verpasste Anrufe ohne Nachricht in den Mailbox-Einstellungen abzuschalten.';

  @override
  String get mailboxFaq => 'Weitere Informationen auf PhoneBlock';

  @override
  String get mailboxDialerError =>
      'Die Telefon-App konnte nicht geöffnet werden.';

  @override
  String get mailboxLinkError => 'Die Webseite konnte nicht geöffnet werden.';

  @override
  String get mailboxStorageError =>
      'Die Mailboxnummer konnte nicht gespeichert oder geladen werden.';

  @override
  String get appTitle => 'PhoneBlock Mobile';

  @override
  String get settings => 'Einstellungen';

  @override
  String get deleteAll => 'Alle löschen';

  @override
  String get noCallsYet => 'Noch keine Anrufe gefiltert';

  @override
  String get noCallsDescription =>
      'PhoneBlock wird eingehende Anrufe automatisch überprüfen und SPAM-Anrufe blockieren.';

  @override
  String get blocked => 'Blockiert';

  @override
  String get accepted => 'Angenommen';

  @override
  String get notBlocked => 'Nicht blockiert';

  @override
  String get missed => 'Verpasst';

  @override
  String votes(int count) {
    return '$count Stimmen';
  }

  @override
  String get viewOnPhoneBlock => 'Auf PhoneBlock anzeigen';

  @override
  String get confirmDeleteAll => 'Alle gefilterten Anrufe löschen?';

  @override
  String get confirmDeleteAllMessage =>
      'Diese Aktion kann nicht rückgängig gemacht werden.';

  @override
  String get cancel => 'Abbrechen';

  @override
  String get delete => 'Löschen';

  @override
  String get settingsTitle => 'Einstellungen';

  @override
  String get callScreening => 'Anruffilterung';

  @override
  String get minSpamReports => 'Minimale SPAM-Meldungen';

  @override
  String minSpamReportsDescription(int count) {
    return 'Nummern werden ab $count Meldungen blockiert';
  }

  @override
  String get blockNumberRanges => 'Nummernbereiche blockieren';

  @override
  String get blockNumberRangesDescription =>
      'Blockiere Bereiche mit vielen SPAM-Meldungen';

  @override
  String get minSpamReportsInRange => 'Minimale SPAM-Meldungen im Bereich';

  @override
  String minSpamReportsInRangeDescription(int count) {
    return 'Bereiche werden ab $count Meldungen blockiert';
  }

  @override
  String get about => 'Über';

  @override
  String get version => 'Version';

  @override
  String get developer => 'Entwickler';

  @override
  String get developerName => 'Bernhard Haumacher';

  @override
  String get diagnosticLog => 'Diagnoseprotokoll';

  @override
  String get diagnosticLogShare => 'Teilen';

  @override
  String get diagnosticLogClear => 'Löschen';

  @override
  String get diagnosticLogRefresh => 'Aktualisieren';

  @override
  String get diagnosticLogEmpty => 'Das Protokoll ist leer.';

  @override
  String get diagnosticLogReadError => '(Protokolldatei gerade nicht lesbar)';

  @override
  String get diagnosticLogClearConfirmTitle => 'Protokoll löschen?';

  @override
  String get diagnosticLogClearConfirmBody =>
      'Alle Einträge des Diagnoseprotokolls werden entfernt.';

  @override
  String get diagnosticLogShareSubject => 'PhoneBlock Diagnoseprotokoll';

  @override
  String get website => 'Website';

  @override
  String get websiteUrl => 'phoneblock.net';

  @override
  String get sourceCode => 'Quellcode';

  @override
  String get sourceCodeLicense => 'Open Source (GPL-3.0)';

  @override
  String get reportProblem => 'Problem melden';

  @override
  String get reportProblemSubtitle => 'GitHub Issues';

  @override
  String get aboutDescription =>
      'PhoneBlock ist ein Open-Source Projekt ohne Tracking und ohne Werbung. Der Dienst wird durch Spenden finanziert.';

  @override
  String get donate => 'Spenden';

  @override
  String pendingCallsNotification(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count neue gefilterte Anrufe',
      one: '1 neuer gefilterter Anruf',
    );
    return '$_temp0';
  }

  @override
  String get tapToOpen => 'Tippen zum Öffnen der App';

  @override
  String get setupWelcome => 'Willkommen bei PhoneBlock Mobile';

  @override
  String get setupPermissionsRequired => 'Erforderliche Berechtigungen';

  @override
  String get grantPermission => 'Berechtigung erteilen';

  @override
  String get continue_ => 'Weiter';

  @override
  String get finish => 'Fertig';

  @override
  String get loginRequired => 'PhoneBlock Anmeldung';

  @override
  String get loginToPhoneBlock => 'Bei PhoneBlock anmelden';

  @override
  String get verifyingLogin => 'Anmeldung wird überprüft...';

  @override
  String get loginFailed => 'Anmeldung fehlgeschlagen';

  @override
  String get loginSuccess => 'Anmeldung erfolgreich!';

  @override
  String get reportAsLegitimate => 'Als legitim melden';

  @override
  String get reportAsSpam => 'Als SPAM melden';

  @override
  String get viewOnPhoneBlockMenu => 'Im Browser öffnen';

  @override
  String get copyNumber => 'Nummer kopieren';

  @override
  String get numberCopied => 'Nummer in Zwischenablage kopiert';

  @override
  String get deleteCall => 'Löschen';

  @override
  String get report => 'Melden';

  @override
  String get notLoggedIn => 'Nicht angemeldet. Bitte melden Sie sich an.';

  @override
  String reportedAsLegitimate(String phoneNumber) {
    return '$phoneNumber als legitim gemeldet';
  }

  @override
  String reportError(String error) {
    return 'Fehler beim Melden: $error';
  }

  @override
  String get numberRejectedByServer =>
      'Die Nummer wurde vom Server nicht akzeptiert. Bitte prüfen Sie das Format.';

  @override
  String reportedAsSpam(String phoneNumber) {
    return '$phoneNumber als SPAM gemeldet';
  }

  @override
  String get selectSpamCategory => 'SPAM-Kategorie wählen';

  @override
  String get errorDeletingAllCalls => 'Fehler beim Löschen aller Anrufe';

  @override
  String get errorDeletingCall => 'Fehler beim Löschen des Anrufs';

  @override
  String get notLoggedInShort => 'Nicht angemeldet';

  @override
  String get errorOpeningPhoneBlock => 'Fehler beim Öffnen von PhoneBlock.';

  @override
  String get permissionNotGranted => 'Berechtigung wurde nicht erteilt.';

  @override
  String get setupTitle => 'PhoneBlock Mobile - Einrichtung';

  @override
  String get welcome => 'Willkommen';

  @override
  String get connectPhoneBlockAccount => 'PhoneBlock-Konto verbinden';

  @override
  String get permissions => 'Berechtigungen';

  @override
  String get allowCallFiltering => 'Anrufe filtern erlauben';

  @override
  String get done => 'Fertig';

  @override
  String get setupComplete => 'Einrichtung abgeschlossen';

  @override
  String get minReportsCount => 'Minimale Anzahl Meldungen';

  @override
  String callsBlockedAfterReports(int count) {
    return 'Anrufe werden ab $count Meldungen blockiert';
  }

  @override
  String rangesBlockedAfterReports(int count) {
    return 'Bereiche werden ab $count Meldungen blockiert';
  }

  @override
  String get welcomeMessage =>
      'Willkommen bei PhoneBlock Mobile!\n\nDiese App hilft Ihnen, Spam-Anrufe automatisch zu blockieren. Dazu benötigen Sie ein kostenloses Konto bei PhoneBlock.net.\n\nVerbinden Sie Ihr PhoneBlock-Konto, um fortzufahren:';

  @override
  String get connectToPhoneBlock => 'Mit PhoneBlock verbinden';

  @override
  String get connectedToPhoneBlock => 'Mit PhoneBlock verbunden';

  @override
  String get accountConnectedSuccessfully => '✓ Konto erfolgreich verbunden';

  @override
  String get permissionsMessage =>
      'Um Spam-Anrufe automatisch zu blockieren, benötigt PhoneBlock Mobile die Berechtigung, eingehende Anrufe zu prüfen.\n\nDiese Berechtigung ist erforderlich, damit die App funktioniert:';

  @override
  String get permissionGranted => 'Berechtigung erteilt';

  @override
  String get permissionGrantedSuccessfully =>
      '✓ Berechtigung erfolgreich erteilt';

  @override
  String get setupCompleteMessage =>
      'Einrichtung abgeschlossen!\n\nPhoneBlock Mobile ist jetzt bereit, Spam-Anrufe zu blockieren. Die App prüft automatisch eingehende Anrufe und blockiert bekannte Spam-Nummern basierend auf der PhoneBlock-Datenbank.\n\nDrücken Sie \"Fertig\", um zur Hauptansicht zu gelangen.';

  @override
  String get verifyingLoginTitle => 'Überprüfe Login';

  @override
  String get loginSuccessMessage => 'Login erfolgreich!';

  @override
  String get redirectingToSetup => 'Weiterleitung zur Einrichtung...';

  @override
  String tokenVerificationFailed(String error) {
    return 'Token-Überprüfung fehlgeschlagen: $error';
  }

  @override
  String get backToSetup => 'Zurück zur Einrichtung';

  @override
  String get tokenBeingVerified => 'Token wird überprüft...';

  @override
  String get failedToOpenPhoneBlock =>
      'PhoneBlock konnte nicht geöffnet werden.';

  @override
  String get ratingLegitimate => 'Legitim';

  @override
  String get ratingAdvertising => 'Werbung';

  @override
  String get ratingSpam => 'SPAM';

  @override
  String get ratingPingCall => 'Ping-Anruf';

  @override
  String get ratingGamble => 'Gewinnspiel';

  @override
  String get ratingFraud => 'Betrug';

  @override
  String get ratingPoll => 'Umfrage';

  @override
  String get noLoginTokenReceived => 'Kein Login-Token empfangen.';

  @override
  String get settingSaved => 'Einstellung gespeichert';

  @override
  String get errorSaving => 'Fehler beim Speichern';

  @override
  String ratePhoneNumber(String phoneNumber) {
    return '$phoneNumber bewerten';
  }

  @override
  String reportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Beschwerden',
      one: '1 Beschwerde',
    );
    return '$_temp0';
  }

  @override
  String rangeReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Beschwerden im Nummernbereich',
      one: '1 Beschwerde im Nummernbereich',
    );
    return '$_temp0';
  }

  @override
  String legitimateReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Legitim-Meldungen',
      one: '1 Legitim-Meldung',
    );
    return '$_temp0';
  }

  @override
  String get noReports => 'Keine Meldungen';

  @override
  String todayTime(String time) {
    return 'Heute, $time';
  }

  @override
  String yesterdayTime(String time) {
    return 'Gestern, $time';
  }

  @override
  String get callHistoryRetention => 'Anrufverlauf-Speicherung';

  @override
  String retentionPeriodDescription(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: 'Anrufe $days Tage behalten',
      one: 'Anrufe 1 Tag behalten',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfinite => 'Alle Anrufe behalten';

  @override
  String retentionDays(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: '$days Tage',
      one: '1 Tag',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfiniteOption => 'Unbegrenzt';

  @override
  String get addCommentSpam => 'Kommentar hinzufügen (Optional)';

  @override
  String get commentHintSpam =>
      'Warum ist das Spam? Worum ging es bei dem Anruf? Bitte höflich bleiben.';

  @override
  String get addCommentLegitimate => 'Kommentar hinzufügen (Optional)';

  @override
  String get commentHintLegitimate =>
      'Warum ist das legitim? Wer hat Sie angerufen? Bitte höflich bleiben.';

  @override
  String get serverSettings => 'Server-Einstellungen';

  @override
  String get serverSettingsDescription =>
      'Verwalten Sie Ihre PhoneBlock-Kontoeinstellungen';

  @override
  String get searchNumber => 'Nummer suchen';

  @override
  String get searchPhoneNumber => 'Telefonnummer suchen';

  @override
  String get enterPhoneNumber => 'Telefonnummer eingeben';

  @override
  String get phoneNumberHint => 'z.B. +43 oder 0043123456';

  @override
  String get search => 'Suchen';

  @override
  String get invalidPhoneNumber => 'Ungültige Telefonnummer';

  @override
  String get blacklistTitle => 'Blacklist';

  @override
  String get blacklistDescription => 'Von Ihnen blockierte Nummern';

  @override
  String get whitelistTitle => 'Whitelist';

  @override
  String get whitelistDescription => 'Von Ihnen als legitim markierte Nummern';

  @override
  String get blacklistEmpty => 'Ihre Blacklist ist leer';

  @override
  String get whitelistEmpty => 'Ihre Whitelist ist leer';

  @override
  String get blacklistEmptyHelp =>
      'Fügen Sie Nummern hinzu, indem Sie unerwünschte Anrufe als Spam melden.';

  @override
  String get whitelistEmptyHelp =>
      'Fügen Sie Nummern hinzu, indem Sie blockierte Anrufe als legitim melden.';

  @override
  String get errorLoadingList => 'Fehler beim Laden der Liste';

  @override
  String get numberRemovedFromList => 'Nummer entfernt';

  @override
  String get errorRemovingNumber => 'Fehler beim Entfernen der Nummer';

  @override
  String get confirmRemoval => 'Entfernen bestätigen';

  @override
  String confirmRemoveFromBlacklist(Object phone) {
    return '$phone von der Blacklist entfernen?';
  }

  @override
  String confirmRemoveFromWhitelist(Object phone) {
    return '$phone von der Whitelist entfernen?';
  }

  @override
  String get remove => 'Entfernen';

  @override
  String get retry => 'Erneut versuchen';

  @override
  String get editComment => 'Kommentar bearbeiten';

  @override
  String get commentLabel => 'Kommentar';

  @override
  String get commentHint => 'Notiz zu dieser Nummer hinzufügen';

  @override
  String get save => 'Speichern';

  @override
  String get commentUpdated => 'Kommentar aktualisiert';

  @override
  String get errorUpdatingComment => 'Fehler beim Aktualisieren des Kommentars';

  @override
  String get notificationsTitle => 'Benachrichtigungen';

  @override
  String get notificationsDescription =>
      'Benachrichtigungen über gefilterte Anrufe anzeigen';

  @override
  String get appearance => 'Erscheinungsbild';

  @override
  String get themeMode => 'Design';

  @override
  String get themeModeDescription => 'Helles oder dunkles Design wählen';

  @override
  String get themeModeSystem => 'Systemstandard';

  @override
  String get themeModeLight => 'Hell';

  @override
  String get themeModeDark => 'Dunkel';

  @override
  String get experimentalFeatures => 'Experimentelle Funktionen';

  @override
  String get answerbotFeature => 'Anrufbeantworter (Answerbot)';

  @override
  String get answerbotFeatureDescription =>
      'Experimentell: SPAM-Anrufbeantworter für die Fritz!Box in der App verwalten';

  @override
  String get answerbotMenuTitle => 'Anrufbeantworter';

  @override
  String get answerbotMenuDescription => 'SPAM-Anrufbeantworter verwalten';

  @override
  String potentialSpamLabel(String rating) {
    return 'Verdächtig: $rating';
  }

  @override
  String get statistics => 'Statistik';

  @override
  String get blockedCallsCount => 'Blockierte Anrufe';

  @override
  String get suspiciousCallsCount => 'Verdächtige Anrufe';

  @override
  String get fritzboxTitle => 'Fritz!Box';

  @override
  String get fritzboxConnected => 'Verbunden und geschützt';

  @override
  String get fritzboxConnectedPlain => 'Verbunden';

  @override
  String get fritzboxOffline => 'Nicht erreichbar';

  @override
  String get fritzboxError => 'Verbindungsfehler';

  @override
  String get fritzboxNotConfiguredShort => 'Nicht eingerichtet';

  @override
  String get fritzboxNotConfigured => 'Keine Fritz!Box eingerichtet';

  @override
  String get fritzboxNotConfiguredDescription =>
      'Verbinden Sie Ihre Fritz!Box, um Anrufe aus Ihrem Festnetz zu sehen.';

  @override
  String get fritzboxConnect => 'Fritz!Box verbinden';

  @override
  String get fritzboxDisconnect => 'Fritz!Box trennen';

  @override
  String get fritzboxDisconnectTitle => 'Fritz!Box trennen?';

  @override
  String get fritzboxDisconnectMessage =>
      'Die gespeicherten Anrufe und Zugangsdaten werden gelöscht.';

  @override
  String get fritzboxSyncNow => 'Jetzt synchronisieren';

  @override
  String get fritzboxSyncDescription => 'Anrufliste von der Fritz!Box abrufen';

  @override
  String get fritzboxLogKnownCallers => 'Bekannte Anrufer protokollieren';

  @override
  String get fritzboxLogKnownCallersDescription =>
      'Auch Anrufe von Nummern aus dem Fritz!Box-Telefonbuch in der Anrufliste anzeigen';

  @override
  String get fritzboxCallFilter => 'Anrufliste filtern';

  @override
  String get fritzboxCallFilterAll => 'Alle Anrufe';

  @override
  String get fritzboxCallFilterTo => 'Anrufe an';

  @override
  String get fritzboxCallFilterBy => 'Angenommen von';

  @override
  String get fritzboxCallFilterMobile => 'Handy';

  @override
  String get fritzboxCallFilterMissed => 'Verpasst';

  @override
  String get fritzboxCallFilterHint =>
      'Ohne Auswahl in einer Gruppe werden alle Anrufe angezeigt.';

  @override
  String get fritzboxCallFilterGone => 'Nicht mehr in der Fritz!Box';

  @override
  String get fritzboxCallFilterRefused =>
      'Die Fritz!Box hat die Abfrage der Rufnummern und Geräte abgelehnt.';

  @override
  String get fritzboxCallFilterFailed =>
      'Rufnummern und Geräte der Fritz!Box konnten nicht abgefragt werden.';

  @override
  String get fritzboxCallFilterFallback =>
      'Angeboten werden die Einträge aus bisherigen Anrufen.';

  @override
  String get callListFiltered => 'Gefiltert';

  @override
  String get callListChangeFilter => 'Filter ändern';

  @override
  String get callListNoMatchingCalls => 'Keine Anrufe für diesen Filter.';

  @override
  String fritzboxSyncComplete(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count neue Anrufe synchronisiert',
      one: '1 neuer Anruf synchronisiert',
      zero: 'Keine neuen Anrufe',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxSyncError => 'Fehler beim Synchronisieren';

  @override
  String get fritzboxVersion => 'FRITZ!OS Version';

  @override
  String get fritzboxHost => 'Adresse';

  @override
  String get fritzboxCachedCalls => 'Gespeicherte Anrufe';

  @override
  String get fritzboxLastSync => 'Letzte Synchronisierung';

  @override
  String get fritzboxJustNow => 'Gerade eben';

  @override
  String fritzboxMinutesAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Vor $count Minuten',
      one: 'Vor 1 Minute',
    );
    return '$_temp0';
  }

  @override
  String fritzboxHoursAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Vor $count Stunden',
      one: 'Vor 1 Stunde',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxWizardTitle => 'Fritz!Box verbinden';

  @override
  String get fritzboxStepDetection => 'Fritz!Box finden';

  @override
  String get fritzboxStepDetectionSubtitle => 'Automatische Suche im Netzwerk';

  @override
  String get fritzboxStepLogin => 'Anmelden';

  @override
  String get fritzboxStepLoginSubtitle => 'Zugangsdaten eingeben';

  @override
  String get fritzboxSearching => 'Suche nach Fritz!Box...';

  @override
  String get fritzboxNotFound => 'Fritz!Box nicht gefunden';

  @override
  String get fritzboxNotFoundDescription =>
      'Die Fritz!Box konnte nicht automatisch gefunden werden. Bitte geben Sie die Adresse manuell ein.';

  @override
  String get fritzboxHostLabel => 'Fritz!Box Adresse';

  @override
  String get fritzboxRetrySearch => 'Erneut suchen';

  @override
  String get fritzboxManualConnect => 'Verbinden';

  @override
  String get fritzboxEnterAddressManually => 'Adresse manuell eingeben';

  @override
  String get fritzboxInvalidAddress =>
      'Ungültige Adresse. Bitte eine IP-Adresse oder einen Hostnamen eingeben.';

  @override
  String get fritzboxChooseDevice =>
      'Mehrere Geräte gefunden. Bitte wählen Sie Ihre Fritz!Box.';

  @override
  String get localNetworkRationale =>
      'Um die Fritz!Box zu finden und mit ihr zu sprechen, braucht PhoneBlock Zugriff auf Ihr Heimnetz.';

  @override
  String get localNetworkAllow => 'Zugriff erlauben';

  @override
  String get localNetworkDenied => 'Zugriff aufs Heimnetz nicht erlaubt';

  @override
  String get localNetworkOpenSettings => 'Einstellungen öffnen';

  @override
  String get fritzboxLoginDescription =>
      'Geben Sie Ihre Fritz!Box Zugangsdaten ein. Sie finden diese in der Fritz!Box Benutzeroberfläche unter System > Fritz!Box-Benutzer.';

  @override
  String get fritzboxShowUsername => 'Benutzername eingeben';

  @override
  String get fritzboxShowUsernameHint =>
      'Normalerweise wird der Standardbenutzer verwendet';

  @override
  String get fritzboxUsernameLabel => 'Benutzername';

  @override
  String get fritzboxPasswordLabel => 'Kennwort';

  @override
  String get fritzboxCredentialsNote =>
      'Ihre Zugangsdaten werden sicher auf Ihrem Gerät gespeichert.';

  @override
  String get fritzboxTestAndSave => 'Testen und Speichern';

  @override
  String get fritzboxConnectionFailed =>
      'Verbindung fehlgeschlagen. Bitte überprüfen Sie die Zugangsdaten.';

  @override
  String get fritzboxFillAllFields => 'Bitte füllen Sie alle Felder aus.';

  @override
  String get fritzboxOfflineBanner =>
      'Fritz!Box nicht erreichbar - zeige gespeicherte Anrufe';

  @override
  String get sourceMobile => 'Mobil';

  @override
  String get sourceFritzbox => 'Fritz!Box';

  @override
  String get fritzboxStepBlocklist => 'Spam-Schutz';

  @override
  String get fritzboxStepBlocklistSubtitle => 'Blockliste einrichten';

  @override
  String get fritzboxBlocklistDescription =>
      'Wählen Sie, wie Ihre Fritz!Box vor Spam-Anrufen geschützt werden soll.';

  @override
  String get fritzboxCardDavTitle => 'CardDAV-Blockliste';

  @override
  String get fritzboxCardDavDescription =>
      'Fritz!Box synchronisiert die Blockliste direkt mit PhoneBlock. Empfohlen für FRITZ!OS 7.20+.';

  @override
  String get fritzboxSkipBlocklist => 'Später einrichten';

  @override
  String get fritzboxSkipBlocklistDescription =>
      'Sie können den Spam-Schutz später in den Einstellungen aktivieren.';

  @override
  String get fritzboxVersionTooOldForCardDav =>
      'CardDAV erfordert FRITZ!OS 7.20 oder neuer. Ihre Fritz!Box hat eine ältere Version.';

  @override
  String get fritzboxFinishSetup => 'Einrichtung abschließen';

  @override
  String get fritzboxPhoneBlockNotLoggedIn =>
      'Bitte melden Sie sich zuerst bei PhoneBlock an.';

  @override
  String get fritzboxCannotGetUsername =>
      'PhoneBlock-Benutzername konnte nicht abgerufen werden.';

  @override
  String get fritzboxBlocklistConfigFailed =>
      'Blockliste konnte nicht eingerichtet werden.';

  @override
  String get fritzboxNeedsSettingsRight =>
      'Dafür braucht der Fritz!Box-Benutzer das Recht „FRITZ!Box Einstellungen“.';

  @override
  String get fritzboxCardDavStatus => 'CardDAV-Status';

  @override
  String get fritzboxCardDavStatusSynced => 'Synchronisiert';

  @override
  String get fritzboxCardDavStatusPending => 'Synchronisierung ausstehend';

  @override
  String get fritzboxCardDavStatusError => 'Synchronisierungsfehler';

  @override
  String get fritzboxCardDavStatusDisabled => 'Deaktiviert';

  @override
  String get fritzboxCardDavNote =>
      'Die Fritz!Box synchronisiert das Telefonbuch einmal täglich um Mitternacht.';

  @override
  String get fritzboxBlocklistMode => 'Spam-Schutz Modus';

  @override
  String get fritzboxBlocklistModeCardDav =>
      'CardDAV (automatische Synchronisierung)';

  @override
  String get fritzboxBlocklistModeNone => 'Nicht aktiviert';

  @override
  String get fritzboxEnableCardDav => 'CardDAV aktivieren';

  @override
  String get fritzboxEnableCardDavDescription =>
      'Spam-Blockliste direkt mit Fritz!Box synchronisieren';

  @override
  String get fritzboxCardDavEnabled => 'CardDAV-Blockliste aktiviert';

  @override
  String get fritzboxDisableCardDav => 'Blockliste entfernen';

  @override
  String get fritzboxDisableCardDavTitle => 'Blockliste entfernen?';

  @override
  String get fritzboxDisableCardDavMessage =>
      'Die Blockliste wird von der Fritz!Box entfernt.';

  @override
  String get fritzboxDisable => 'Entfernen';

  @override
  String get fritzboxCardDavDisabled => 'Blockliste entfernt';

  @override
  String get fritzboxAnswerbotTitle => 'Anrufbeantworter';

  @override
  String get fritzboxAnswerbotActive => 'Anrufbeantworter aktiv';

  @override
  String get fritzboxAnswerbotPaused => 'Anrufbeantworter pausiert';

  @override
  String get fritzboxAnswerbotNotRegistered =>
      'Anrufbeantworter nicht verbunden';

  @override
  String get fritzboxAnswerbotEnabling => 'Aktiviere Anrufbeantworter...';

  @override
  String get fritzboxAnswerbotDescription =>
      'SPAM-Anrufe werden automatisch vom PhoneBlock-Anrufbeantworter beantwortet.';

  @override
  String get fritzboxEnableAnswerbot => 'Anrufbeantworter aktivieren';

  @override
  String get fritzboxEnableAnswerbotDescription =>
      'SPAM-Anrufe automatisch vom PhoneBlock-Anrufbeantworter beantworten lassen';

  @override
  String get fritzboxDisableAnswerbot => 'Anrufbeantworter entfernen';

  @override
  String get fritzboxDisableAnswerbotTitle => 'Anrufbeantworter entfernen?';

  @override
  String get fritzboxDisableAnswerbotMessage =>
      'Der PhoneBlock-Anrufbeantworter wird von der Fritz!Box entfernt und auf dem Server deaktiviert.';

  @override
  String get fritzboxAnswerbotEnabled => 'Anrufbeantworter aktiviert';

  @override
  String get fritzboxAnswerbotDisabled => 'Anrufbeantworter deaktiviert';

  @override
  String get fritzboxAnswerbotSetupFailed =>
      'Anrufbeantworter konnte nicht eingerichtet werden.';

  @override
  String get fritzboxAnswerbotStepCreating => 'Erstelle Anrufbeantworter...';

  @override
  String get fritzboxAnswerbotStepDetecting => 'Prüfe externen Zugang...';

  @override
  String get fritzboxAnswerbotStepDynDns => 'Konfiguriere DynDNS...';

  @override
  String get fritzboxAnswerbotStepWaitingDynDns =>
      'Warte auf DynDNS-Registrierung...';

  @override
  String get fritzboxAnswerbotStepSip => 'Registriere SIP-Gerät...';

  @override
  String get fritzboxAnswerbotStepInternetAccess =>
      'Aktiviere Internetzugriff...';

  @override
  String get fritzboxAnswerbotStepEnabling => 'Aktiviere Anrufbeantworter...';

  @override
  String get fritzboxAnswerbotStepWaiting => 'Warte auf Registrierung...';

  @override
  String get fritzboxAnswerbotSetupTitle => 'Anrufbeantworter einrichten';

  @override
  String get fritzboxAnswerbotSetupSuccess =>
      'Der Anrufbeantworter wurde erfolgreich eingerichtet und ist jetzt aktiv.';

  @override
  String fritzboxAnswerbotSetupErrorDetail(String error) {
    return 'Fehler: $error';
  }

  @override
  String get fritzboxAnswerbotStepSecondFactor =>
      'Bitte bestätigen Sie den Zugang an Ihrer Fritz!Box...';

  @override
  String get fritzboxSecondFactorButton =>
      'Drücken Sie eine beliebige Taste an der Fritz!Box';

  @override
  String fritzboxSecondFactorDtmf(String code) {
    return 'Oder wählen Sie $code an einem angeschlossenen Telefon';
  }

  @override
  String get fritzboxAnswerbotSettings => 'Answerbot-Einstellungen';

  @override
  String get wildcardRulesHeader => 'Wildcard-Regeln';

  @override
  String get blockedNumbersHeader => 'Gesperrte Nummern';

  @override
  String get addNumber => 'Nummer hinzufügen';

  @override
  String get phoneNumberLabel => 'Telefonnummer';

  @override
  String get wildcardToggle => 'Nummernbereich sperren';

  @override
  String get wildcardOnlyBlacklist =>
      'Platzhalter (*) sind nur in der Sperrliste möglich.';

  @override
  String get wildcardHint =>
      'Sperrt alle Nummern, die mit diesem Präfix beginnen';

  @override
  String get wildcardTooShort =>
      'Präfix muss mindestens eine Landesvorwahl enthalten (z.B. +43)';

  @override
  String get wildcardInvalidFormat =>
      'Ungültiges Nummernformat. Bitte internationale Vorwahl verwenden (z.B. +43 oder 0043).';

  @override
  String get wildcardDuplicate => 'Dieser Nummernbereich ist bereits gesperrt.';

  @override
  String get wildcardAdded => 'Nummernbereich gesperrt';

  @override
  String get wildcardRemoved => 'Wildcard-Regel entfernt';

  @override
  String get wildcardAddFailed =>
      'Nummernbereich konnte nicht gesperrt werden: PhoneBlock nicht erreichbar. Bitte später erneut versuchen.';

  @override
  String get wildcardRemoveFailed =>
      'Wildcard-Regel konnte nicht entfernt werden: PhoneBlock nicht erreichbar. Bitte später erneut versuchen.';

  @override
  String confirmRemoveWildcard(String prefix) {
    return 'Wildcard-Regel $prefix* wirklich entfernen?';
  }

  @override
  String get numberAdded => 'Nummer zur Blacklist hinzugefügt';

  @override
  String get addCommentWildcard => 'Kommentar hinzufügen (Optional)';

  @override
  String get commentHintWildcard => 'Warum sperren Sie diesen Nummernbereich?';

  @override
  String get next => 'Weiter';

  @override
  String get add => 'Hinzufügen';

  @override
  String get onPersonalBlocklist => 'Auf deiner Blockliste';

  @override
  String get wildcardBlocked => 'Wildcard-Regel';

  @override
  String matchedWildcardFilter(String prefix) {
    return 'Filter: $prefix';
  }

  @override
  String get blocklistCache => 'Blocklist-Cache';

  @override
  String blocklistCachedEntries(int count) {
    return '$count Nummern';
  }

  @override
  String blocklistLastSync(String time) {
    return 'Letzte Synchronisierung: $time';
  }

  @override
  String get blocklistLastSyncNever => 'Nie';

  @override
  String blocklistLastSyncAgoDays(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Tagen',
      one: 'Tag',
    );
    return 'vor $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoHours(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Stunden',
      one: 'Stunde',
    );
    return 'vor $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoMinutes(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Minuten',
      one: 'Minute',
    );
    return 'vor $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoSeconds(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Sekunden',
      one: 'Sekunde',
    );
    return 'vor $count $_temp0';
  }

  @override
  String get blocklistVersion => 'Version';

  @override
  String get blocklistSyncNow => 'Jetzt synchronisieren';

  @override
  String get blocklistSyncing => 'Synchronisiere...';

  @override
  String get blocklistSyncSuccess => 'Blocklist-Synchronisierung erfolgreich';

  @override
  String get blocklistSyncFailed => 'Blocklist-Synchronisierung fehlgeschlagen';

  @override
  String personalizedAddedDate(String date) {
    return 'Hinzugefügt: $date';
  }

  @override
  String get countryFilterTitle => 'Anrufe aus dem Ausland blockieren';

  @override
  String get countryFilterDescription =>
      'Nur Anrufe aus den erlaubten Ländern kommen durch.';

  @override
  String get countryFilterOff => 'Aus';

  @override
  String get allowedCountries => 'Erlaubte Länder';

  @override
  String get addCountry => 'Land hinzufügen';

  @override
  String get searchCountry => 'Land oder Vorwahl suchen';

  @override
  String countrySharedCallingCode(String countries) {
    return 'Gilt auch für $countries';
  }

  @override
  String get countryFilterKeepOne =>
      'Mindestens ein Land muss erlaubt bleiben.';

  @override
  String get countryFilterBlocked => 'Länderfilter';

  @override
  String get blockHiddenNumbers => 'Anrufe mit unterdrückter Nummer blockieren';

  @override
  String get blockHiddenNumbersDescription =>
      'Anrufe ohne übermittelte Rufnummer werden abgewiesen.';

  @override
  String get hiddenNumber => 'Unterdrückte Nummer';

  @override
  String get hiddenNumberBlocked => 'Anonym';

  @override
  String get addContact => 'Kontakt anlegen';

  @override
  String get addContactTitle => 'Kontakt in der Fritz!Box anlegen';

  @override
  String get addContactName => 'Name';

  @override
  String get addContactNameRequired => 'Bitte einen Namen eingeben.';

  @override
  String get addContactNumberType => 'Art der Nummer';

  @override
  String get numberTypeHome => 'Privat';

  @override
  String get numberTypeMobile => 'Mobil';

  @override
  String get numberTypeWork => 'Geschäftlich';

  @override
  String get numberTypeFaxHome => 'Fax privat';

  @override
  String get numberTypeFaxWork => 'Fax geschäftlich';

  @override
  String get addContactVip => 'Wichtige Person (VIP)';

  @override
  String get addContactPhonebook => 'Telefonbuch';

  @override
  String get addContactChangePhonebook => 'Ändern';

  @override
  String phonebookReadOnly(String name) {
    return '$name (synchronisiert, schreibgeschützt)';
  }

  @override
  String get addContactPickPhonebook =>
      'Bitte das Telefonbuch wählen, in das der Kontakt eingetragen wird.';

  @override
  String get addContactNotWritable =>
      'Dieses Telefonbuch ist synchronisiert und schreibgeschützt. Bitte ein anderes wählen.';

  @override
  String get addContactPhonebookMoved =>
      'Das gespeicherte Telefonbuch gibt es nicht mehr. Bitte erneut wählen.';

  @override
  String get addContactNoWritablePhonebook =>
      'Die Fritz!Box hat kein Telefonbuch, in das Kontakte eingetragen werden können.';

  @override
  String get addContactPhonebooksUnreadable =>
      'Die Telefonbücher der Fritz!Box konnten nicht gelesen werden. Bitte später erneut versuchen.';

  @override
  String addContactError(String error) {
    return 'Kontakt konnte nicht angelegt werden: $error';
  }

  @override
  String contactAdded(String name) {
    return '$name wurde ins Telefonbuch der Fritz!Box eingetragen.';
  }

  @override
  String get fritzboxNotReachableForContact =>
      'Fritz!Box nicht erreichbar. Kontakte für Fritz!Box-Anrufe können nur im Heimnetz angelegt werden.';

  @override
  String get noContactsApp =>
      'Keine Kontakte-App gefunden, mit der der Kontakt angelegt werden kann.';
}
