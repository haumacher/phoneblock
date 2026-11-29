import 'dart:async';

import 'package:flutter/foundation.dart';
import 'package:flutter/widgets.dart';
import 'package:flutter_localizations/flutter_localizations.dart';
import 'package:intl/intl.dart' as intl;

import 'app_localizations_ar.dart';
import 'app_localizations_da.dart';
import 'app_localizations_de.dart';
import 'app_localizations_el.dart';
import 'app_localizations_en.dart';
import 'app_localizations_es.dart';
import 'app_localizations_fr.dart';
import 'app_localizations_it.dart';
import 'app_localizations_nb.dart';
import 'app_localizations_nl.dart';
import 'app_localizations_pl.dart';
import 'app_localizations_sv.dart';
import 'app_localizations_uk.dart';
import 'app_localizations_zh.dart';

// ignore_for_file: type=lint

/// Callers can lookup localized strings with an instance of AppLocalizations
/// returned by `AppLocalizations.of(context)`.
///
/// Applications need to include `AppLocalizations.delegate()` in their app's
/// `localizationDelegates` list, and the locales they support in the app's
/// `supportedLocales` list. For example:
///
/// ```dart
/// import 'l10n/app_localizations.dart';
///
/// return MaterialApp(
///   localizationsDelegates: AppLocalizations.localizationsDelegates,
///   supportedLocales: AppLocalizations.supportedLocales,
///   home: MyApplicationHome(),
/// );
/// ```
///
/// ## Update pubspec.yaml
///
/// Please make sure to update your pubspec.yaml to include the following
/// packages:
///
/// ```yaml
/// dependencies:
///   # Internationalization support.
///   flutter_localizations:
///     sdk: flutter
///   intl: any # Use the pinned version from flutter_localizations
///
///   # Rest of dependencies
/// ```
///
/// ## iOS Applications
///
/// iOS applications define key application metadata, including supported
/// locales, in an Info.plist file that is built into the application bundle.
/// To configure the locales supported by your app, you’ll need to edit this
/// file.
///
/// First, open your project’s ios/Runner.xcworkspace Xcode workspace file.
/// Then, in the Project Navigator, open the Info.plist file under the Runner
/// project’s Runner folder.
///
/// Next, select the Information Property List item, select Add Item from the
/// Editor menu, then select Localizations from the pop-up menu.
///
/// Select and expand the newly-created Localizations item then, for each
/// locale your application supports, add a new item and select the locale
/// you wish to add from the pop-up menu in the Value field. This list should
/// be consistent with the languages listed in the AppLocalizations.supportedLocales
/// property.
abstract class AppLocalizations {
  AppLocalizations(String locale)
      : localeName = intl.Intl.canonicalizedLocale(locale.toString());

  final String localeName;

  static AppLocalizations? of(BuildContext context) {
    return Localizations.of<AppLocalizations>(context, AppLocalizations);
  }

  static const LocalizationsDelegate<AppLocalizations> delegate =
      _AppLocalizationsDelegate();

  /// A list of this localizations delegate along with the default localizations
  /// delegates.
  ///
  /// Returns a list of localizations delegates containing this delegate along with
  /// GlobalMaterialLocalizations.delegate, GlobalCupertinoLocalizations.delegate,
  /// and GlobalWidgetsLocalizations.delegate.
  ///
  /// Additional delegates can be added by appending to this list in
  /// MaterialApp. This list does not have to be used at all if a custom list
  /// of delegates is preferred or required.
  static const List<LocalizationsDelegate<dynamic>> localizationsDelegates =
      <LocalizationsDelegate<dynamic>>[
    delegate,
    GlobalMaterialLocalizations.delegate,
    GlobalCupertinoLocalizations.delegate,
    GlobalWidgetsLocalizations.delegate,
  ];

  /// A list of this localizations delegate's supported locales.
  static const List<Locale> supportedLocales = <Locale>[
    Locale('ar'),
    Locale('da'),
    Locale('de'),
    Locale('el'),
    Locale('en'),
    Locale('es'),
    Locale('fr'),
    Locale('it'),
    Locale('nb'),
    Locale('nl'),
    Locale('pl'),
    Locale('sv'),
    Locale('uk'),
    Locale('zh')
  ];

  /// Title of the busy forwarding help screen
  ///
  /// In de, this message translates to:
  /// **'Mailbox bei blockierten Anrufen'**
  String get mailboxForwardingTitle;

  /// Settings subtitle for busy forwarding help
  ///
  /// In de, this message translates to:
  /// **'Weiterleitung bei besetzt prüfen oder ändern'**
  String get mailboxForwardingSubtitle;

  /// Why blocked calls may reach voicemail
  ///
  /// In de, this message translates to:
  /// **'PhoneBlock weist Anrufe von blockierten Nummern ab. Ihr Mobilfunknetz meldet dem Anrufer dann besetzt und leitet den Anruf möglicherweise an Ihre Mailbox weiter.'**
  String get mailboxForwardingExplanation;

  /// Consequences of disabling busy forwarding
  ///
  /// In de, this message translates to:
  /// **'Wenn Sie nur die Weiterleitung bei besetzt ausschalten, bleiben die Weiterleitungen bei Nichtannahme und Nichterreichbarkeit unverändert. Auch Anrufer, deren Anruf Sie selbst abweisen, hören dann besetzt und erreichen nicht die Mailbox.'**
  String get mailboxForwardingTradeoff;

  /// Reminder to check and save the mailbox number before disabling forwarding
  ///
  /// In de, this message translates to:
  /// **'Prüfen Sie vor dem Abschalten den Status und notieren Sie die angezeigte Mailboxnummer. Sie können sie unten für das spätere Wiedereinschalten speichern. Die Schaltflächen öffnen die Telefon-App mit dem passenden Code; tippen Sie dort auf Anrufen.'**
  String get mailboxForwardingReminder;

  /// Button to check busy forwarding
  ///
  /// In de, this message translates to:
  /// **'Status prüfen'**
  String get mailboxCheckStatus;

  /// Button to disable busy forwarding
  ///
  /// In de, this message translates to:
  /// **'Mailbox bei besetzt abschalten'**
  String get mailboxDisableBusy;

  /// Button to enable busy forwarding again
  ///
  /// In de, this message translates to:
  /// **'Wieder einschalten (rückgängig)'**
  String get mailboxEnableBusy;

  /// Heading for the explicit mailbox number fallback
  ///
  /// In de, this message translates to:
  /// **'Falls sich die Weiterleitung nicht wieder einschalten lässt'**
  String get mailboxFallbackTitle;

  /// Hint for the mailbox number field
  ///
  /// In de, this message translates to:
  /// **'Mailboxnummer aus „Status prüfen“'**
  String get mailboxNumberHint;

  /// Validation error for a mailbox number
  ///
  /// In de, this message translates to:
  /// **'Geben Sie nur Ziffern und optional ein führendes + ein.'**
  String get mailboxNumberInvalid;

  /// Button to register and enable busy forwarding with a number
  ///
  /// In de, this message translates to:
  /// **'Mit Mailboxnummer einschalten'**
  String get mailboxEnableWithNumber;

  /// Carrier compatibility advice for the busy-forwarding codes
  ///
  /// In de, this message translates to:
  /// **'Die Codes funktionieren in den meisten GSM- und LTE-Netzen. Manche Anbieter verwenden andere Codes. Fragen Sie gegebenenfalls bei Ihrem Anbieter nach.'**
  String get mailboxCarrierHint;

  /// Tip to turn off the carrier's missed-call SMS
  ///
  /// In de, this message translates to:
  /// **'Viele Anbieter erlauben außerdem, die SMS über verpasste Anrufe ohne Nachricht in den Mailbox-Einstellungen abzuschalten.'**
  String get mailboxSmsHint;

  /// Link to mailbox FAQ
  ///
  /// In de, this message translates to:
  /// **'Weitere Informationen auf PhoneBlock'**
  String get mailboxFaq;

  /// Error when no dialer can be opened
  ///
  /// In de, this message translates to:
  /// **'Die Telefon-App konnte nicht geöffnet werden.'**
  String get mailboxDialerError;

  /// Error when the mailbox FAQ cannot be opened
  ///
  /// In de, this message translates to:
  /// **'Die Webseite konnte nicht geöffnet werden.'**
  String get mailboxLinkError;

  /// Error reading or saving the mailbox number
  ///
  /// In de, this message translates to:
  /// **'Die Mailboxnummer konnte nicht gespeichert oder geladen werden.'**
  String get mailboxStorageError;

  /// Application title
  ///
  /// In de, this message translates to:
  /// **'PhoneBlock Mobile'**
  String get appTitle;

  /// Settings menu item
  ///
  /// In de, this message translates to:
  /// **'Einstellungen'**
  String get settings;

  /// Delete all button tooltip
  ///
  /// In de, this message translates to:
  /// **'Alle löschen'**
  String get deleteAll;

  /// Empty state title
  ///
  /// In de, this message translates to:
  /// **'Noch keine Anrufe gefiltert'**
  String get noCallsYet;

  /// Empty state description
  ///
  /// In de, this message translates to:
  /// **'PhoneBlock wird eingehende Anrufe automatisch überprüfen und SPAM-Anrufe blockieren.'**
  String get noCallsDescription;

  /// Label for blocked calls
  ///
  /// In de, this message translates to:
  /// **'Blockiert'**
  String get blocked;

  /// Label for calls that were answered (Fritz!Box calls)
  ///
  /// In de, this message translates to:
  /// **'Angenommen'**
  String get accepted;

  /// Label for mobile-screened calls that were let through (not blocked) by the call screener
  ///
  /// In de, this message translates to:
  /// **'Nicht blockiert'**
  String get notBlocked;

  /// Label for missed calls
  ///
  /// In de, this message translates to:
  /// **'Verpasst'**
  String get missed;

  /// Number of votes for a phone number
  ///
  /// In de, this message translates to:
  /// **'{count} Stimmen'**
  String votes(int count);

  /// Menu item to view number on PhoneBlock website
  ///
  /// In de, this message translates to:
  /// **'Auf PhoneBlock anzeigen'**
  String get viewOnPhoneBlock;

  /// Confirmation dialog title
  ///
  /// In de, this message translates to:
  /// **'Alle gefilterten Anrufe löschen?'**
  String get confirmDeleteAll;

  /// Confirmation dialog message
  ///
  /// In de, this message translates to:
  /// **'Diese Aktion kann nicht rückgängig gemacht werden.'**
  String get confirmDeleteAllMessage;

  /// Cancel button
  ///
  /// In de, this message translates to:
  /// **'Abbrechen'**
  String get cancel;

  /// Delete button
  ///
  /// In de, this message translates to:
  /// **'Löschen'**
  String get delete;

  /// Settings screen title
  ///
  /// In de, this message translates to:
  /// **'Einstellungen'**
  String get settingsTitle;

  /// Call screening section header
  ///
  /// In de, this message translates to:
  /// **'Anruffilterung'**
  String get callScreening;

  /// Minimum spam reports setting
  ///
  /// In de, this message translates to:
  /// **'Minimale SPAM-Meldungen'**
  String get minSpamReports;

  /// Description for minimum spam reports
  ///
  /// In de, this message translates to:
  /// **'Nummern werden ab {count} Meldungen blockiert'**
  String minSpamReportsDescription(int count);

  /// Block number ranges toggle
  ///
  /// In de, this message translates to:
  /// **'Nummernbereiche blockieren'**
  String get blockNumberRanges;

  /// Description for block number ranges
  ///
  /// In de, this message translates to:
  /// **'Blockiere Bereiche mit vielen SPAM-Meldungen'**
  String get blockNumberRangesDescription;

  /// Minimum spam reports in range setting
  ///
  /// In de, this message translates to:
  /// **'Minimale SPAM-Meldungen im Bereich'**
  String get minSpamReportsInRange;

  /// Description for minimum spam reports in range
  ///
  /// In de, this message translates to:
  /// **'Bereiche werden ab {count} Meldungen blockiert'**
  String minSpamReportsInRangeDescription(int count);

  /// About section header
  ///
  /// In de, this message translates to:
  /// **'Über'**
  String get about;

  /// Version label
  ///
  /// In de, this message translates to:
  /// **'Version'**
  String get version;

  /// Developer label
  ///
  /// In de, this message translates to:
  /// **'Entwickler'**
  String get developer;

  /// Developer name
  ///
  /// In de, this message translates to:
  /// **'Bernhard Haumacher'**
  String get developerName;

  /// Settings entry and viewer title for the diagnostic log.
  ///
  /// In de, this message translates to:
  /// **'Diagnoseprotokoll'**
  String get diagnosticLog;

  /// Share action in the log viewer.
  ///
  /// In de, this message translates to:
  /// **'Teilen'**
  String get diagnosticLogShare;

  /// Clear action in the log viewer.
  ///
  /// In de, this message translates to:
  /// **'Löschen'**
  String get diagnosticLogClear;

  /// Refresh action in the log viewer.
  ///
  /// In de, this message translates to:
  /// **'Aktualisieren'**
  String get diagnosticLogRefresh;

  /// Placeholder when no log content is available.
  ///
  /// In de, this message translates to:
  /// **'Das Protokoll ist leer.'**
  String get diagnosticLogEmpty;

  /// Shown when a log file cannot be read due to concurrent access.
  ///
  /// In de, this message translates to:
  /// **'(Protokolldatei gerade nicht lesbar)'**
  String get diagnosticLogReadError;

  /// Confirmation dialog title.
  ///
  /// In de, this message translates to:
  /// **'Protokoll löschen?'**
  String get diagnosticLogClearConfirmTitle;

  /// Confirmation dialog body.
  ///
  /// In de, this message translates to:
  /// **'Alle Einträge des Diagnoseprotokolls werden entfernt.'**
  String get diagnosticLogClearConfirmBody;

  /// Subject line when sharing the log.
  ///
  /// In de, this message translates to:
  /// **'PhoneBlock Diagnoseprotokoll'**
  String get diagnosticLogShareSubject;

  /// Website label
  ///
  /// In de, this message translates to:
  /// **'Website'**
  String get website;

  /// Website URL
  ///
  /// In de, this message translates to:
  /// **'phoneblock.net'**
  String get websiteUrl;

  /// Source code label
  ///
  /// In de, this message translates to:
  /// **'Quellcode'**
  String get sourceCode;

  /// Source code license
  ///
  /// In de, this message translates to:
  /// **'Open Source (GPL-3.0)'**
  String get sourceCodeLicense;

  /// Report problem link label
  ///
  /// In de, this message translates to:
  /// **'Problem melden'**
  String get reportProblem;

  /// Report problem link subtitle
  ///
  /// In de, this message translates to:
  /// **'GitHub Issues'**
  String get reportProblemSubtitle;

  /// About description text
  ///
  /// In de, this message translates to:
  /// **'PhoneBlock ist ein Open-Source Projekt ohne Tracking und ohne Werbung. Der Dienst wird durch Spenden finanziert.'**
  String get aboutDescription;

  /// Donate button
  ///
  /// In de, this message translates to:
  /// **'Spenden'**
  String get donate;

  /// Notification title for pending filtered calls
  ///
  /// In de, this message translates to:
  /// **'{count, plural, =1{1 neuer gefilterter Anruf} other{{count} neue gefilterte Anrufe}}'**
  String pendingCallsNotification(int count);

  /// Notification text to tap to open
  ///
  /// In de, this message translates to:
  /// **'Tippen zum Öffnen der App'**
  String get tapToOpen;

  /// Setup wizard welcome message
  ///
  /// In de, this message translates to:
  /// **'Willkommen bei PhoneBlock Mobile'**
  String get setupWelcome;

  /// Setup permissions required header
  ///
  /// In de, this message translates to:
  /// **'Erforderliche Berechtigungen'**
  String get setupPermissionsRequired;

  /// Grant permission button
  ///
  /// In de, this message translates to:
  /// **'Berechtigung erteilen'**
  String get grantPermission;

  /// Continue button
  ///
  /// In de, this message translates to:
  /// **'Weiter'**
  String get continue_;

  /// Finish button
  ///
  /// In de, this message translates to:
  /// **'Fertig'**
  String get finish;

  /// Login required header
  ///
  /// In de, this message translates to:
  /// **'PhoneBlock Anmeldung'**
  String get loginRequired;

  /// Login button text
  ///
  /// In de, this message translates to:
  /// **'Bei PhoneBlock anmelden'**
  String get loginToPhoneBlock;

  /// Verifying login message
  ///
  /// In de, this message translates to:
  /// **'Anmeldung wird überprüft...'**
  String get verifyingLogin;

  /// Login failed message
  ///
  /// In de, this message translates to:
  /// **'Anmeldung fehlgeschlagen'**
  String get loginFailed;

  /// Login success message
  ///
  /// In de, this message translates to:
  /// **'Anmeldung erfolgreich!'**
  String get loginSuccess;

  /// Menu item to report as legitimate
  ///
  /// In de, this message translates to:
  /// **'Als legitim melden'**
  String get reportAsLegitimate;

  /// Menu item to report as spam
  ///
  /// In de, this message translates to:
  /// **'Als SPAM melden'**
  String get reportAsSpam;

  /// Menu item to open the number's PhoneBlock page in the in-app browser
  ///
  /// In de, this message translates to:
  /// **'Im Browser öffnen'**
  String get viewOnPhoneBlockMenu;

  /// Menu item to copy the phone number to the clipboard
  ///
  /// In de, this message translates to:
  /// **'Nummer kopieren'**
  String get copyNumber;

  /// Snackbar message after copying the phone number to the clipboard
  ///
  /// In de, this message translates to:
  /// **'Nummer in Zwischenablage kopiert'**
  String get numberCopied;

  /// Menu item to delete call
  ///
  /// In de, this message translates to:
  /// **'Löschen'**
  String get deleteCall;

  /// Report button
  ///
  /// In de, this message translates to:
  /// **'Melden'**
  String get report;

  /// Not logged in error message
  ///
  /// In de, this message translates to:
  /// **'Nicht angemeldet. Bitte melden Sie sich an.'**
  String get notLoggedIn;

  /// Successfully reported as legitimate
  ///
  /// In de, this message translates to:
  /// **'{phoneNumber} als legitim gemeldet'**
  String reportedAsLegitimate(String phoneNumber);

  /// Error reporting number
  ///
  /// In de, this message translates to:
  /// **'Fehler beim Melden: {error}'**
  String reportError(String error);

  /// Error when the server rejects an exact personalized-list number
  ///
  /// In de, this message translates to:
  /// **'Die Nummer wurde vom Server nicht akzeptiert. Bitte prüfen Sie das Format.'**
  String get numberRejectedByServer;

  /// Successfully reported as spam
  ///
  /// In de, this message translates to:
  /// **'{phoneNumber} als SPAM gemeldet'**
  String reportedAsSpam(String phoneNumber);

  /// Select spam category dialog title
  ///
  /// In de, this message translates to:
  /// **'SPAM-Kategorie wählen'**
  String get selectSpamCategory;

  /// Error deleting all calls
  ///
  /// In de, this message translates to:
  /// **'Fehler beim Löschen aller Anrufe'**
  String get errorDeletingAllCalls;

  /// Error deleting single call
  ///
  /// In de, this message translates to:
  /// **'Fehler beim Löschen des Anrufs'**
  String get errorDeletingCall;

  /// Not logged in - short version
  ///
  /// In de, this message translates to:
  /// **'Nicht angemeldet'**
  String get notLoggedInShort;

  /// Error opening PhoneBlock website
  ///
  /// In de, this message translates to:
  /// **'Fehler beim Öffnen von PhoneBlock.'**
  String get errorOpeningPhoneBlock;

  /// Permission not granted message
  ///
  /// In de, this message translates to:
  /// **'Berechtigung wurde nicht erteilt.'**
  String get permissionNotGranted;

  /// Setup wizard title
  ///
  /// In de, this message translates to:
  /// **'PhoneBlock Mobile - Einrichtung'**
  String get setupTitle;

  /// Welcome header
  ///
  /// In de, this message translates to:
  /// **'Willkommen'**
  String get welcome;

  /// Connect PhoneBlock account subtitle
  ///
  /// In de, this message translates to:
  /// **'PhoneBlock-Konto verbinden'**
  String get connectPhoneBlockAccount;

  /// Permissions header
  ///
  /// In de, this message translates to:
  /// **'Berechtigungen'**
  String get permissions;

  /// Allow call filtering subtitle
  ///
  /// In de, this message translates to:
  /// **'Anrufe filtern erlauben'**
  String get allowCallFiltering;

  /// Done header
  ///
  /// In de, this message translates to:
  /// **'Fertig'**
  String get done;

  /// Setup complete subtitle
  ///
  /// In de, this message translates to:
  /// **'Einrichtung abgeschlossen'**
  String get setupComplete;

  /// Minimum reports count label
  ///
  /// In de, this message translates to:
  /// **'Minimale Anzahl Meldungen'**
  String get minReportsCount;

  /// Description for calls blocked after reports
  ///
  /// In de, this message translates to:
  /// **'Anrufe werden ab {count} Meldungen blockiert'**
  String callsBlockedAfterReports(int count);

  /// Description for ranges blocked after reports
  ///
  /// In de, this message translates to:
  /// **'Bereiche werden ab {count} Meldungen blockiert'**
  String rangesBlockedAfterReports(int count);

  /// Welcome message in setup wizard
  ///
  /// In de, this message translates to:
  /// **'Willkommen bei PhoneBlock Mobile!\n\nDiese App hilft Ihnen, Spam-Anrufe automatisch zu blockieren. Dazu benötigen Sie ein kostenloses Konto bei PhoneBlock.net.\n\nVerbinden Sie Ihr PhoneBlock-Konto, um fortzufahren:'**
  String get welcomeMessage;

  /// Button to connect to PhoneBlock
  ///
  /// In de, this message translates to:
  /// **'Mit PhoneBlock verbinden'**
  String get connectToPhoneBlock;

  /// Status message when connected
  ///
  /// In de, this message translates to:
  /// **'Mit PhoneBlock verbunden'**
  String get connectedToPhoneBlock;

  /// Success message for account connection
  ///
  /// In de, this message translates to:
  /// **'✓ Konto erfolgreich verbunden'**
  String get accountConnectedSuccessfully;

  /// Permissions explanation message
  ///
  /// In de, this message translates to:
  /// **'Um Spam-Anrufe automatisch zu blockieren, benötigt PhoneBlock Mobile die Berechtigung, eingehende Anrufe zu prüfen.\n\nDiese Berechtigung ist erforderlich, damit die App funktioniert:'**
  String get permissionsMessage;

  /// Status when permission is granted
  ///
  /// In de, this message translates to:
  /// **'Berechtigung erteilt'**
  String get permissionGranted;

  /// Success message for permission granted
  ///
  /// In de, this message translates to:
  /// **'✓ Berechtigung erfolgreich erteilt'**
  String get permissionGrantedSuccessfully;

  /// Setup complete message
  ///
  /// In de, this message translates to:
  /// **'Einrichtung abgeschlossen!\n\nPhoneBlock Mobile ist jetzt bereit, Spam-Anrufe zu blockieren. Die App prüft automatisch eingehende Anrufe und blockiert bekannte Spam-Nummern basierend auf der PhoneBlock-Datenbank.\n\nDrücken Sie \"Fertig\", um zur Hauptansicht zu gelangen.'**
  String get setupCompleteMessage;

  /// Title for login verification screen
  ///
  /// In de, this message translates to:
  /// **'Überprüfe Login'**
  String get verifyingLoginTitle;

  /// Login success message
  ///
  /// In de, this message translates to:
  /// **'Login erfolgreich!'**
  String get loginSuccessMessage;

  /// Redirecting to setup message
  ///
  /// In de, this message translates to:
  /// **'Weiterleitung zur Einrichtung...'**
  String get redirectingToSetup;

  /// Token verification failed message
  ///
  /// In de, this message translates to:
  /// **'Token-Überprüfung fehlgeschlagen: {error}'**
  String tokenVerificationFailed(String error);

  /// Back to setup button
  ///
  /// In de, this message translates to:
  /// **'Zurück zur Einrichtung'**
  String get backToSetup;

  /// Token being verified message
  ///
  /// In de, this message translates to:
  /// **'Token wird überprüft...'**
  String get tokenBeingVerified;

  /// Failed to open PhoneBlock error
  ///
  /// In de, this message translates to:
  /// **'PhoneBlock konnte nicht geöffnet werden.'**
  String get failedToOpenPhoneBlock;

  /// Legitimate rating label
  ///
  /// In de, this message translates to:
  /// **'Legitim'**
  String get ratingLegitimate;

  /// Advertising rating label
  ///
  /// In de, this message translates to:
  /// **'Werbung'**
  String get ratingAdvertising;

  /// SPAM rating label
  ///
  /// In de, this message translates to:
  /// **'SPAM'**
  String get ratingSpam;

  /// Ping call rating label
  ///
  /// In de, this message translates to:
  /// **'Ping-Anruf'**
  String get ratingPingCall;

  /// Gamble/Prize draw rating label
  ///
  /// In de, this message translates to:
  /// **'Gewinnspiel'**
  String get ratingGamble;

  /// Fraud rating label
  ///
  /// In de, this message translates to:
  /// **'Betrug'**
  String get ratingFraud;

  /// Poll/Survey rating label
  ///
  /// In de, this message translates to:
  /// **'Umfrage'**
  String get ratingPoll;

  /// Error message when no login token is received
  ///
  /// In de, this message translates to:
  /// **'Kein Login-Token empfangen.'**
  String get noLoginTokenReceived;

  /// Success message when setting is saved
  ///
  /// In de, this message translates to:
  /// **'Einstellung gespeichert'**
  String get settingSaved;

  /// Error message when saving fails
  ///
  /// In de, this message translates to:
  /// **'Fehler beim Speichern'**
  String get errorSaving;

  /// Title for rating screen
  ///
  /// In de, this message translates to:
  /// **'{phoneNumber} bewerten'**
  String ratePhoneNumber(String phoneNumber);

  /// Number of reports for a phone number
  ///
  /// In de, this message translates to:
  /// **'{count, plural, =1{1 Beschwerde} other{{count} Beschwerden}}'**
  String reportsCount(int count);

  /// Number of range reports for a phone number (aggregated from similar numbers)
  ///
  /// In de, this message translates to:
  /// **'{count, plural, =1{1 Beschwerde im Nummernbereich} other{{count} Beschwerden im Nummernbereich}}'**
  String rangeReportsCount(int count);

  /// Number of legitimate reports for a phone number
  ///
  /// In de, this message translates to:
  /// **'{count, plural, =1{1 Legitim-Meldung} other{{count} Legitim-Meldungen}}'**
  String legitimateReportsCount(int count);

  /// No reports available for this number
  ///
  /// In de, this message translates to:
  /// **'Keine Meldungen'**
  String get noReports;

  /// Today with time
  ///
  /// In de, this message translates to:
  /// **'Heute, {time}'**
  String todayTime(String time);

  /// Yesterday with time
  ///
  /// In de, this message translates to:
  /// **'Gestern, {time}'**
  String yesterdayTime(String time);

  /// Call history retention setting title
  ///
  /// In de, this message translates to:
  /// **'Anrufverlauf-Speicherung'**
  String get callHistoryRetention;

  /// Retention period description with days
  ///
  /// In de, this message translates to:
  /// **'{days, plural, =1{Anrufe 1 Tag behalten} other{Anrufe {days} Tage behalten}}'**
  String retentionPeriodDescription(int days);

  /// Keep all calls option
  ///
  /// In de, this message translates to:
  /// **'Alle Anrufe behalten'**
  String get retentionInfinite;

  /// Number of days for retention period
  ///
  /// In de, this message translates to:
  /// **'{days, plural, =1{1 Tag} other{{days} Tage}}'**
  String retentionDays(int days);

  /// Infinite retention option
  ///
  /// In de, this message translates to:
  /// **'Unbegrenzt'**
  String get retentionInfiniteOption;

  /// Add comment dialog title for spam
  ///
  /// In de, this message translates to:
  /// **'Kommentar hinzufügen (Optional)'**
  String get addCommentSpam;

  /// Comment text field hint for spam
  ///
  /// In de, this message translates to:
  /// **'Warum ist das Spam? Worum ging es bei dem Anruf? Bitte höflich bleiben.'**
  String get commentHintSpam;

  /// Add comment dialog title for legitimate
  ///
  /// In de, this message translates to:
  /// **'Kommentar hinzufügen (Optional)'**
  String get addCommentLegitimate;

  /// Comment text field hint for legitimate
  ///
  /// In de, this message translates to:
  /// **'Warum ist das legitim? Wer hat Sie angerufen? Bitte höflich bleiben.'**
  String get commentHintLegitimate;

  /// Server settings menu item
  ///
  /// In de, this message translates to:
  /// **'Server-Einstellungen'**
  String get serverSettings;

  /// Description for server settings
  ///
  /// In de, this message translates to:
  /// **'Verwalten Sie Ihre PhoneBlock-Kontoeinstellungen'**
  String get serverSettingsDescription;

  /// Search number button tooltip
  ///
  /// In de, this message translates to:
  /// **'Nummer suchen'**
  String get searchNumber;

  /// Search phone number dialog title
  ///
  /// In de, this message translates to:
  /// **'Telefonnummer suchen'**
  String get searchPhoneNumber;

  /// Enter phone number label
  ///
  /// In de, this message translates to:
  /// **'Telefonnummer eingeben'**
  String get enterPhoneNumber;

  /// Hint text for phone number input field
  ///
  /// In de, this message translates to:
  /// **'z.B. +43 oder 0043123456'**
  String get phoneNumberHint;

  /// Search button
  ///
  /// In de, this message translates to:
  /// **'Suchen'**
  String get search;

  /// Validation error for an invalid exact phone number
  ///
  /// In de, this message translates to:
  /// **'Ungültige Telefonnummer'**
  String get invalidPhoneNumber;

  /// Blacklist screen title
  ///
  /// In de, this message translates to:
  /// **'Blacklist'**
  String get blacklistTitle;

  /// Blacklist description in settings
  ///
  /// In de, this message translates to:
  /// **'Von Ihnen blockierte Nummern'**
  String get blacklistDescription;

  /// Whitelist screen title
  ///
  /// In de, this message translates to:
  /// **'Whitelist'**
  String get whitelistTitle;

  /// Whitelist description in settings
  ///
  /// In de, this message translates to:
  /// **'Von Ihnen als legitim markierte Nummern'**
  String get whitelistDescription;

  /// Empty blacklist message
  ///
  /// In de, this message translates to:
  /// **'Ihre Blacklist ist leer'**
  String get blacklistEmpty;

  /// Empty whitelist message
  ///
  /// In de, this message translates to:
  /// **'Ihre Whitelist ist leer'**
  String get whitelistEmpty;

  /// Help text explaining how to add numbers to blacklist
  ///
  /// In de, this message translates to:
  /// **'Fügen Sie Nummern hinzu, indem Sie unerwünschte Anrufe als Spam melden.'**
  String get blacklistEmptyHelp;

  /// Help text explaining how to add numbers to whitelist
  ///
  /// In de, this message translates to:
  /// **'Fügen Sie Nummern hinzu, indem Sie blockierte Anrufe als legitim melden.'**
  String get whitelistEmptyHelp;

  /// Error loading list message
  ///
  /// In de, this message translates to:
  /// **'Fehler beim Laden der Liste'**
  String get errorLoadingList;

  /// Success message when number is removed
  ///
  /// In de, this message translates to:
  /// **'Nummer entfernt'**
  String get numberRemovedFromList;

  /// Error removing number message
  ///
  /// In de, this message translates to:
  /// **'Fehler beim Entfernen der Nummer'**
  String get errorRemovingNumber;

  /// Confirm removal dialog title
  ///
  /// In de, this message translates to:
  /// **'Entfernen bestätigen'**
  String get confirmRemoval;

  /// Confirm remove from blacklist message
  ///
  /// In de, this message translates to:
  /// **'{phone} von der Blacklist entfernen?'**
  String confirmRemoveFromBlacklist(Object phone);

  /// Confirm remove from whitelist message
  ///
  /// In de, this message translates to:
  /// **'{phone} von der Whitelist entfernen?'**
  String confirmRemoveFromWhitelist(Object phone);

  /// Remove button text
  ///
  /// In de, this message translates to:
  /// **'Entfernen'**
  String get remove;

  /// Retry button text
  ///
  /// In de, this message translates to:
  /// **'Erneut versuchen'**
  String get retry;

  /// No description provided for @editComment.
  ///
  /// In de, this message translates to:
  /// **'Kommentar bearbeiten'**
  String get editComment;

  /// No description provided for @commentLabel.
  ///
  /// In de, this message translates to:
  /// **'Kommentar'**
  String get commentLabel;

  /// No description provided for @commentHint.
  ///
  /// In de, this message translates to:
  /// **'Notiz zu dieser Nummer hinzufügen'**
  String get commentHint;

  /// No description provided for @save.
  ///
  /// In de, this message translates to:
  /// **'Speichern'**
  String get save;

  /// No description provided for @commentUpdated.
  ///
  /// In de, this message translates to:
  /// **'Kommentar aktualisiert'**
  String get commentUpdated;

  /// No description provided for @errorUpdatingComment.
  ///
  /// In de, this message translates to:
  /// **'Fehler beim Aktualisieren des Kommentars'**
  String get errorUpdatingComment;

  /// Notifications toggle title in settings
  ///
  /// In de, this message translates to:
  /// **'Benachrichtigungen'**
  String get notificationsTitle;

  /// Notifications toggle description in settings
  ///
  /// In de, this message translates to:
  /// **'Benachrichtigungen über gefilterte Anrufe anzeigen'**
  String get notificationsDescription;

  /// Appearance section header
  ///
  /// In de, this message translates to:
  /// **'Erscheinungsbild'**
  String get appearance;

  /// Theme mode setting label
  ///
  /// In de, this message translates to:
  /// **'Design'**
  String get themeMode;

  /// Theme mode description
  ///
  /// In de, this message translates to:
  /// **'Helles oder dunkles Design wählen'**
  String get themeModeDescription;

  /// System theme mode option
  ///
  /// In de, this message translates to:
  /// **'Systemstandard'**
  String get themeModeSystem;

  /// Light theme mode option
  ///
  /// In de, this message translates to:
  /// **'Hell'**
  String get themeModeLight;

  /// Dark theme mode option
  ///
  /// In de, this message translates to:
  /// **'Dunkel'**
  String get themeModeDark;

  /// Experimental features section header
  ///
  /// In de, this message translates to:
  /// **'Experimentelle Funktionen'**
  String get experimentalFeatures;

  /// Answerbot feature toggle title
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter (Answerbot)'**
  String get answerbotFeature;

  /// Answerbot feature toggle description
  ///
  /// In de, this message translates to:
  /// **'Experimentell: SPAM-Anrufbeantworter für die Fritz!Box in der App verwalten'**
  String get answerbotFeatureDescription;

  /// Answerbot menu item title
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter'**
  String get answerbotMenuTitle;

  /// Answerbot menu item description
  ///
  /// In de, this message translates to:
  /// **'SPAM-Anrufbeantworter verwalten'**
  String get answerbotMenuDescription;

  /// Label for calls that weren't blocked but have spam votes
  ///
  /// In de, this message translates to:
  /// **'Verdächtig: {rating}'**
  String potentialSpamLabel(String rating);

  /// Statistics section header
  ///
  /// In de, this message translates to:
  /// **'Statistik'**
  String get statistics;

  /// Label for total blocked calls count
  ///
  /// In de, this message translates to:
  /// **'Blockierte Anrufe'**
  String get blockedCallsCount;

  /// Label for total suspicious calls count
  ///
  /// In de, this message translates to:
  /// **'Verdächtige Anrufe'**
  String get suspiciousCallsCount;

  /// Fritz!Box menu title
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box'**
  String get fritzboxTitle;

  /// Fritz!Box connected and spam-protected status
  ///
  /// In de, this message translates to:
  /// **'Verbunden und geschützt'**
  String get fritzboxConnected;

  /// Fritz!Box connected; the PhoneBlock blocklist phonebook is not (yet) synced, so no protection is claimed
  ///
  /// In de, this message translates to:
  /// **'Verbunden'**
  String get fritzboxConnectedPlain;

  /// Fritz!Box offline status
  ///
  /// In de, this message translates to:
  /// **'Nicht erreichbar'**
  String get fritzboxOffline;

  /// Fritz!Box error status
  ///
  /// In de, this message translates to:
  /// **'Verbindungsfehler'**
  String get fritzboxError;

  /// Fritz!Box not configured - short
  ///
  /// In de, this message translates to:
  /// **'Nicht eingerichtet'**
  String get fritzboxNotConfiguredShort;

  /// Fritz!Box not configured title
  ///
  /// In de, this message translates to:
  /// **'Keine Fritz!Box eingerichtet'**
  String get fritzboxNotConfigured;

  /// Fritz!Box not configured description
  ///
  /// In de, this message translates to:
  /// **'Verbinden Sie Ihre Fritz!Box, um Anrufe aus Ihrem Festnetz zu sehen.'**
  String get fritzboxNotConfiguredDescription;

  /// Connect Fritz!Box button
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box verbinden'**
  String get fritzboxConnect;

  /// Disconnect Fritz!Box button
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box trennen'**
  String get fritzboxDisconnect;

  /// Disconnect confirmation title
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box trennen?'**
  String get fritzboxDisconnectTitle;

  /// Disconnect confirmation message
  ///
  /// In de, this message translates to:
  /// **'Die gespeicherten Anrufe und Zugangsdaten werden gelöscht.'**
  String get fritzboxDisconnectMessage;

  /// Sync now button
  ///
  /// In de, this message translates to:
  /// **'Jetzt synchronisieren'**
  String get fritzboxSyncNow;

  /// Sync description
  ///
  /// In de, this message translates to:
  /// **'Anrufliste von der Fritz!Box abrufen'**
  String get fritzboxSyncDescription;

  /// Switch on the Fritz!Box settings screen: also import calls from callers with a name in the Fritz!Box phonebook into the call list (same wording as the dongle UI)
  ///
  /// In de, this message translates to:
  /// **'Bekannte Anrufer protokollieren'**
  String get fritzboxLogKnownCallers;

  /// Subtitle of the switch that also imports calls from known callers (Fritz!Box phonebook) into the call list
  ///
  /// In de, this message translates to:
  /// **'Auch Anrufe von Nummern aus dem Fritz!Box-Telefonbuch in der Anrufliste anzeigen'**
  String get fritzboxLogKnownCallersDescription;

  /// Fritz!Box settings entry and title of the screen that selects which calls the call list shows
  ///
  /// In de, this message translates to:
  /// **'Anrufliste filtern'**
  String get fritzboxCallFilter;

  /// Subtitle of the call list filter entry when no filter is set
  ///
  /// In de, this message translates to:
  /// **'Alle Anrufe'**
  String get fritzboxCallFilterAll;

  /// Group heading in the call list filter: the called number (the phone itself or an own number of the Fritz!Box)
  ///
  /// In de, this message translates to:
  /// **'Anrufe an'**
  String get fritzboxCallFilterTo;

  /// Group heading in the call list filter: the device that answered the call
  ///
  /// In de, this message translates to:
  /// **'Angenommen von'**
  String get fritzboxCallFilterBy;

  /// Filter entry for calls screened on the phone itself (not via the Fritz!Box)
  ///
  /// In de, this message translates to:
  /// **'Handy'**
  String get fritzboxCallFilterMobile;

  /// Filter entry for Fritz!Box calls no device answered (missed or rejected)
  ///
  /// In de, this message translates to:
  /// **'Verpasst'**
  String get fritzboxCallFilterMissed;

  /// Hint on the call list filter screen: a group with nothing checked does not restrict the list
  ///
  /// In de, this message translates to:
  /// **'Ohne Auswahl in einer Gruppe werden alle Anrufe angezeigt.'**
  String get fritzboxCallFilterHint;

  /// Subtitle of a selected filter entry the Fritz!Box no longer has (it can still be unchecked)
  ///
  /// In de, this message translates to:
  /// **'Nicht mehr in der Fritz!Box'**
  String get fritzboxCallFilterGone;

  /// Shown on the call list filter screen when the Fritz!Box refuses to list its numbers and devices (missing rights)
  ///
  /// In de, this message translates to:
  /// **'Die Fritz!Box hat die Abfrage der Rufnummern und Geräte abgelehnt.'**
  String get fritzboxCallFilterRefused;

  /// Shown on the call list filter screen when the Fritz!Box is not reachable or a query failed
  ///
  /// In de, this message translates to:
  /// **'Rufnummern und Geräte der Fritz!Box konnten nicht abgefragt werden.'**
  String get fritzboxCallFilterFailed;

  /// Second line after the refused/failed message: the entries come from already imported calls
  ///
  /// In de, this message translates to:
  /// **'Angeboten werden die Einträge aus bisherigen Anrufen.'**
  String get fritzboxCallFilterFallback;

  /// Indicator above the call list when a call list filter is active
  ///
  /// In de, this message translates to:
  /// **'Gefiltert'**
  String get callListFiltered;

  /// Link next to the 'filtered' indicator above the call list, opens the filter screen
  ///
  /// In de, this message translates to:
  /// **'Filter ändern'**
  String get callListChangeFilter;

  /// Shown instead of the call list when calls exist but the filter hides all of them
  ///
  /// In de, this message translates to:
  /// **'Keine Anrufe für diesen Filter.'**
  String get callListNoMatchingCalls;

  /// Sync complete message
  ///
  /// In de, this message translates to:
  /// **'{count, plural, =0{Keine neuen Anrufe} =1{1 neuer Anruf synchronisiert} other{{count} neue Anrufe synchronisiert}}'**
  String fritzboxSyncComplete(int count);

  /// Sync error message
  ///
  /// In de, this message translates to:
  /// **'Fehler beim Synchronisieren'**
  String get fritzboxSyncError;

  /// Fritz!OS version label
  ///
  /// In de, this message translates to:
  /// **'FRITZ!OS Version'**
  String get fritzboxVersion;

  /// Fritz!Box host address label
  ///
  /// In de, this message translates to:
  /// **'Adresse'**
  String get fritzboxHost;

  /// Cached calls count label
  ///
  /// In de, this message translates to:
  /// **'Gespeicherte Anrufe'**
  String get fritzboxCachedCalls;

  /// Last sync label
  ///
  /// In de, this message translates to:
  /// **'Letzte Synchronisierung'**
  String get fritzboxLastSync;

  /// Just now time label
  ///
  /// In de, this message translates to:
  /// **'Gerade eben'**
  String get fritzboxJustNow;

  /// Minutes ago label
  ///
  /// In de, this message translates to:
  /// **'{count, plural, =1{Vor 1 Minute} other{Vor {count} Minuten}}'**
  String fritzboxMinutesAgo(int count);

  /// Hours ago label
  ///
  /// In de, this message translates to:
  /// **'{count, plural, =1{Vor 1 Stunde} other{Vor {count} Stunden}}'**
  String fritzboxHoursAgo(int count);

  /// Wizard title
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box verbinden'**
  String get fritzboxWizardTitle;

  /// Detection step title
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box finden'**
  String get fritzboxStepDetection;

  /// Detection step subtitle
  ///
  /// In de, this message translates to:
  /// **'Automatische Suche im Netzwerk'**
  String get fritzboxStepDetectionSubtitle;

  /// Login step title
  ///
  /// In de, this message translates to:
  /// **'Anmelden'**
  String get fritzboxStepLogin;

  /// Login step subtitle
  ///
  /// In de, this message translates to:
  /// **'Zugangsdaten eingeben'**
  String get fritzboxStepLoginSubtitle;

  /// Searching message
  ///
  /// In de, this message translates to:
  /// **'Suche nach Fritz!Box...'**
  String get fritzboxSearching;

  /// Not found message
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box nicht gefunden'**
  String get fritzboxNotFound;

  /// Not found description
  ///
  /// In de, this message translates to:
  /// **'Die Fritz!Box konnte nicht automatisch gefunden werden. Bitte geben Sie die Adresse manuell ein.'**
  String get fritzboxNotFoundDescription;

  /// Host field label
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box Adresse'**
  String get fritzboxHostLabel;

  /// Retry search button
  ///
  /// In de, this message translates to:
  /// **'Erneut suchen'**
  String get fritzboxRetrySearch;

  /// Manual connect button
  ///
  /// In de, this message translates to:
  /// **'Verbinden'**
  String get fritzboxManualConnect;

  /// Fritz!Box setup: button to enter the Fritz!Box address (IP or host name) by hand instead of using the search result
  ///
  /// In de, this message translates to:
  /// **'Adresse manuell eingeben'**
  String get fritzboxEnterAddressManually;

  /// Fritz!Box setup: error for a manually entered address that is neither an IP address nor a host name
  ///
  /// In de, this message translates to:
  /// **'Ungültige Adresse. Bitte eine IP-Adresse oder einen Hostnamen eingeben.'**
  String get fritzboxInvalidAddress;

  /// Fritz!Box setup: shown above the list when several devices (e.g. Fritz!Box and mesh repeater) were found
  ///
  /// In de, this message translates to:
  /// **'Mehrere Geräte gefunden. Bitte wählen Sie Ihre Fritz!Box.'**
  String get fritzboxChooseDevice;

  /// Explanation shown before Android asks for the local network permission (Android 17), needed to reach the Fritz!Box
  ///
  /// In de, this message translates to:
  /// **'Um die Fritz!Box zu finden und mit ihr zu sprechen, braucht PhoneBlock Zugriff auf Ihr Heimnetz.'**
  String get localNetworkRationale;

  /// Button that opens the Android dialog asking for local network access
  ///
  /// In de, this message translates to:
  /// **'Zugriff erlauben'**
  String get localNetworkAllow;

  /// Fritz!Box status/error: the app has no permission to access the local network, so the Fritz!Box cannot be reached
  ///
  /// In de, this message translates to:
  /// **'Zugriff aufs Heimnetz nicht erlaubt'**
  String get localNetworkDenied;

  /// Button that opens the Android app settings to grant the local network permission
  ///
  /// In de, this message translates to:
  /// **'Einstellungen öffnen'**
  String get localNetworkOpenSettings;

  /// Login description
  ///
  /// In de, this message translates to:
  /// **'Geben Sie Ihre Fritz!Box Zugangsdaten ein. Sie finden diese in der Fritz!Box Benutzeroberfläche unter System > Fritz!Box-Benutzer.'**
  String get fritzboxLoginDescription;

  /// Switch label to show the username field in the login step
  ///
  /// In de, this message translates to:
  /// **'Benutzername eingeben'**
  String get fritzboxShowUsername;

  /// Hint below the username toggle explaining that the default user is used automatically
  ///
  /// In de, this message translates to:
  /// **'Normalerweise wird der Standardbenutzer verwendet'**
  String get fritzboxShowUsernameHint;

  /// Username field label
  ///
  /// In de, this message translates to:
  /// **'Benutzername'**
  String get fritzboxUsernameLabel;

  /// Password field label
  ///
  /// In de, this message translates to:
  /// **'Kennwort'**
  String get fritzboxPasswordLabel;

  /// Credentials security note
  ///
  /// In de, this message translates to:
  /// **'Ihre Zugangsdaten werden sicher auf Ihrem Gerät gespeichert.'**
  String get fritzboxCredentialsNote;

  /// Test and save button
  ///
  /// In de, this message translates to:
  /// **'Testen und Speichern'**
  String get fritzboxTestAndSave;

  /// Connection failed message
  ///
  /// In de, this message translates to:
  /// **'Verbindung fehlgeschlagen. Bitte überprüfen Sie die Zugangsdaten.'**
  String get fritzboxConnectionFailed;

  /// Fill all fields message
  ///
  /// In de, this message translates to:
  /// **'Bitte füllen Sie alle Felder aus.'**
  String get fritzboxFillAllFields;

  /// Offline banner message
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box nicht erreichbar - zeige gespeicherte Anrufe'**
  String get fritzboxOfflineBanner;

  /// Mobile source label
  ///
  /// In de, this message translates to:
  /// **'Mobil'**
  String get sourceMobile;

  /// Fritz!Box source label
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box'**
  String get sourceFritzbox;

  /// Wizard step title for blocklist configuration
  ///
  /// In de, this message translates to:
  /// **'Spam-Schutz'**
  String get fritzboxStepBlocklist;

  /// Wizard step subtitle for blocklist configuration
  ///
  /// In de, this message translates to:
  /// **'Blockliste einrichten'**
  String get fritzboxStepBlocklistSubtitle;

  /// Description text for blocklist setup step
  ///
  /// In de, this message translates to:
  /// **'Wählen Sie, wie Ihre Fritz!Box vor Spam-Anrufen geschützt werden soll.'**
  String get fritzboxBlocklistDescription;

  /// Title for CardDAV blocklist option
  ///
  /// In de, this message translates to:
  /// **'CardDAV-Blockliste'**
  String get fritzboxCardDavTitle;

  /// Description for CardDAV blocklist option
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box synchronisiert die Blockliste direkt mit PhoneBlock. Empfohlen für FRITZ!OS 7.20+.'**
  String get fritzboxCardDavDescription;

  /// Option to skip blocklist setup
  ///
  /// In de, this message translates to:
  /// **'Später einrichten'**
  String get fritzboxSkipBlocklist;

  /// Description for skip option
  ///
  /// In de, this message translates to:
  /// **'Sie können den Spam-Schutz später in den Einstellungen aktivieren.'**
  String get fritzboxSkipBlocklistDescription;

  /// Warning when FRITZ!OS version is too old for CardDAV
  ///
  /// In de, this message translates to:
  /// **'CardDAV erfordert FRITZ!OS 7.20 oder neuer. Ihre Fritz!Box hat eine ältere Version.'**
  String get fritzboxVersionTooOldForCardDav;

  /// Button to finish wizard setup
  ///
  /// In de, this message translates to:
  /// **'Einrichtung abschließen'**
  String get fritzboxFinishSetup;

  /// Error when PhoneBlock login is required
  ///
  /// In de, this message translates to:
  /// **'Bitte melden Sie sich zuerst bei PhoneBlock an.'**
  String get fritzboxPhoneBlockNotLoggedIn;

  /// Error when username cannot be retrieved
  ///
  /// In de, this message translates to:
  /// **'PhoneBlock-Benutzername konnte nicht abgerufen werden.'**
  String get fritzboxCannotGetUsername;

  /// Error when blocklist configuration fails
  ///
  /// In de, this message translates to:
  /// **'Blockliste konnte nicht eingerichtet werden.'**
  String get fritzboxBlocklistConfigFailed;

  /// Shown when the Fritz!Box refuses a change (blocklist phonebook, answer bot, DynDNS) because the Fritz!Box user lacks the right 'FRITZ!Box Einstellungen' (keep that right's name as shown in the Fritz!Box user interface)
  ///
  /// In de, this message translates to:
  /// **'Dafür braucht der Fritz!Box-Benutzer das Recht „FRITZ!Box Einstellungen“.'**
  String get fritzboxNeedsSettingsRight;

  /// CardDAV status label in settings
  ///
  /// In de, this message translates to:
  /// **'CardDAV-Status'**
  String get fritzboxCardDavStatus;

  /// CardDAV status when synced
  ///
  /// In de, this message translates to:
  /// **'Synchronisiert'**
  String get fritzboxCardDavStatusSynced;

  /// CardDAV status when sync is pending
  ///
  /// In de, this message translates to:
  /// **'Synchronisierung ausstehend'**
  String get fritzboxCardDavStatusPending;

  /// CardDAV status when there is an error
  ///
  /// In de, this message translates to:
  /// **'Synchronisierungsfehler'**
  String get fritzboxCardDavStatusError;

  /// CardDAV status when disabled
  ///
  /// In de, this message translates to:
  /// **'Deaktiviert'**
  String get fritzboxCardDavStatusDisabled;

  /// CardDAV sync frequency note
  ///
  /// In de, this message translates to:
  /// **'Die Fritz!Box synchronisiert das Telefonbuch einmal täglich um Mitternacht.'**
  String get fritzboxCardDavNote;

  /// Blocklist mode setting label
  ///
  /// In de, this message translates to:
  /// **'Spam-Schutz Modus'**
  String get fritzboxBlocklistMode;

  /// CardDAV blocklist mode description
  ///
  /// In de, this message translates to:
  /// **'CardDAV (automatische Synchronisierung)'**
  String get fritzboxBlocklistModeCardDav;

  /// No blocklist mode description
  ///
  /// In de, this message translates to:
  /// **'Nicht aktiviert'**
  String get fritzboxBlocklistModeNone;

  /// Enable CardDAV button
  ///
  /// In de, this message translates to:
  /// **'CardDAV aktivieren'**
  String get fritzboxEnableCardDav;

  /// Enable CardDAV description
  ///
  /// In de, this message translates to:
  /// **'Spam-Blockliste direkt mit Fritz!Box synchronisieren'**
  String get fritzboxEnableCardDavDescription;

  /// CardDAV enabled success message
  ///
  /// In de, this message translates to:
  /// **'CardDAV-Blockliste aktiviert'**
  String get fritzboxCardDavEnabled;

  /// Remove blocklist button
  ///
  /// In de, this message translates to:
  /// **'Blockliste entfernen'**
  String get fritzboxDisableCardDav;

  /// Remove blocklist dialog title
  ///
  /// In de, this message translates to:
  /// **'Blockliste entfernen?'**
  String get fritzboxDisableCardDavTitle;

  /// Remove blocklist dialog message
  ///
  /// In de, this message translates to:
  /// **'Die Blockliste wird von der Fritz!Box entfernt.'**
  String get fritzboxDisableCardDavMessage;

  /// Remove button
  ///
  /// In de, this message translates to:
  /// **'Entfernen'**
  String get fritzboxDisable;

  /// Blocklist removed success message
  ///
  /// In de, this message translates to:
  /// **'Blockliste entfernt'**
  String get fritzboxCardDavDisabled;

  /// Answer bot section title in Fritz!Box settings
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter'**
  String get fritzboxAnswerbotTitle;

  /// Answer bot active status
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter aktiv'**
  String get fritzboxAnswerbotActive;

  /// Answer bot paused/disabled on server
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter pausiert'**
  String get fritzboxAnswerbotPaused;

  /// Answer bot enabled but SIP registration not successful
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter nicht verbunden'**
  String get fritzboxAnswerbotNotRegistered;

  /// Progress message while enabling answerbot and waiting for SIP registration
  ///
  /// In de, this message translates to:
  /// **'Aktiviere Anrufbeantworter...'**
  String get fritzboxAnswerbotEnabling;

  /// Answer bot active description
  ///
  /// In de, this message translates to:
  /// **'SPAM-Anrufe werden automatisch vom PhoneBlock-Anrufbeantworter beantwortet.'**
  String get fritzboxAnswerbotDescription;

  /// Enable answer bot button
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter aktivieren'**
  String get fritzboxEnableAnswerbot;

  /// Enable answer bot description
  ///
  /// In de, this message translates to:
  /// **'SPAM-Anrufe automatisch vom PhoneBlock-Anrufbeantworter beantworten lassen'**
  String get fritzboxEnableAnswerbotDescription;

  /// Remove answer bot button
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter entfernen'**
  String get fritzboxDisableAnswerbot;

  /// Remove answer bot confirmation title
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter entfernen?'**
  String get fritzboxDisableAnswerbotTitle;

  /// Remove answer bot confirmation message
  ///
  /// In de, this message translates to:
  /// **'Der PhoneBlock-Anrufbeantworter wird von der Fritz!Box entfernt und auf dem Server deaktiviert.'**
  String get fritzboxDisableAnswerbotMessage;

  /// Answer bot enabled success message
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter aktiviert'**
  String get fritzboxAnswerbotEnabled;

  /// Answer bot disabled success message
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter deaktiviert'**
  String get fritzboxAnswerbotDisabled;

  /// Answer bot setup failed error message
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter konnte nicht eingerichtet werden.'**
  String get fritzboxAnswerbotSetupFailed;

  /// Progress step: creating answer bot on server
  ///
  /// In de, this message translates to:
  /// **'Erstelle Anrufbeantworter...'**
  String get fritzboxAnswerbotStepCreating;

  /// Progress step: detecting external access
  ///
  /// In de, this message translates to:
  /// **'Prüfe externen Zugang...'**
  String get fritzboxAnswerbotStepDetecting;

  /// Progress step: configuring DynDNS
  ///
  /// In de, this message translates to:
  /// **'Konfiguriere DynDNS...'**
  String get fritzboxAnswerbotStepDynDns;

  /// Progress step: waiting for DynDNS
  ///
  /// In de, this message translates to:
  /// **'Warte auf DynDNS-Registrierung...'**
  String get fritzboxAnswerbotStepWaitingDynDns;

  /// Progress step: registering SIP device
  ///
  /// In de, this message translates to:
  /// **'Registriere SIP-Gerät...'**
  String get fritzboxAnswerbotStepSip;

  /// Progress step: enabling internet access for the SIP device
  ///
  /// In de, this message translates to:
  /// **'Aktiviere Internetzugriff...'**
  String get fritzboxAnswerbotStepInternetAccess;

  /// Progress step: enabling answer bot
  ///
  /// In de, this message translates to:
  /// **'Aktiviere Anrufbeantworter...'**
  String get fritzboxAnswerbotStepEnabling;

  /// Progress step: waiting for SIP registration
  ///
  /// In de, this message translates to:
  /// **'Warte auf Registrierung...'**
  String get fritzboxAnswerbotStepWaiting;

  /// Title for the answer bot setup screen
  ///
  /// In de, this message translates to:
  /// **'Anrufbeantworter einrichten'**
  String get fritzboxAnswerbotSetupTitle;

  /// Success message after answer bot setup completes
  ///
  /// In de, this message translates to:
  /// **'Der Anrufbeantworter wurde erfolgreich eingerichtet und ist jetzt aktiv.'**
  String get fritzboxAnswerbotSetupSuccess;

  /// Error detail shown for a failed setup step
  ///
  /// In de, this message translates to:
  /// **'Fehler: {error}'**
  String fritzboxAnswerbotSetupErrorDetail(String error);

  /// Progress step: waiting for second factor authentication on Fritz!Box
  ///
  /// In de, this message translates to:
  /// **'Bitte bestätigen Sie den Zugang an Ihrer Fritz!Box...'**
  String get fritzboxAnswerbotStepSecondFactor;

  /// 2FA method: press any button on the Fritz!Box device
  ///
  /// In de, this message translates to:
  /// **'Drücken Sie eine beliebige Taste an der Fritz!Box'**
  String get fritzboxSecondFactorButton;

  /// 2FA method: dial DTMF code on a connected phone
  ///
  /// In de, this message translates to:
  /// **'Oder wählen Sie {code} an einem angeschlossenen Telefon'**
  String fritzboxSecondFactorDtmf(String code);

  /// Answerbot settings link in Fritz!Box settings
  ///
  /// In de, this message translates to:
  /// **'Answerbot-Einstellungen'**
  String get fritzboxAnswerbotSettings;

  /// Section header for wildcard blocking rules in the blocklist view
  ///
  /// In de, this message translates to:
  /// **'Wildcard-Regeln'**
  String get wildcardRulesHeader;

  /// Section header for individually blocked numbers in the blocklist view
  ///
  /// In de, this message translates to:
  /// **'Gesperrte Nummern'**
  String get blockedNumbersHeader;

  /// Title for the add-number dialog
  ///
  /// In de, this message translates to:
  /// **'Nummer hinzufügen'**
  String get addNumber;

  /// Label for phone number input field
  ///
  /// In de, this message translates to:
  /// **'Telefonnummer'**
  String get phoneNumberLabel;

  /// Label for the wildcard toggle switch
  ///
  /// In de, this message translates to:
  /// **'Nummernbereich sperren'**
  String get wildcardToggle;

  /// Validation error when a wildcard is entered on the whitelist
  ///
  /// In de, this message translates to:
  /// **'Platzhalter (*) sind nur in der Sperrliste möglich.'**
  String get wildcardOnlyBlacklist;

  /// Help text shown when wildcard toggle is on
  ///
  /// In de, this message translates to:
  /// **'Sperrt alle Nummern, die mit diesem Präfix beginnen'**
  String get wildcardHint;

  /// Validation error when wildcard prefix is too short
  ///
  /// In de, this message translates to:
  /// **'Präfix muss mindestens eine Landesvorwahl enthalten (z.B. +43)'**
  String get wildcardTooShort;

  /// Validation error when wildcard prefix has invalid format
  ///
  /// In de, this message translates to:
  /// **'Ungültiges Nummernformat. Bitte internationale Vorwahl verwenden (z.B. +43 oder 0043).'**
  String get wildcardInvalidFormat;

  /// Error when wildcard prefix already exists
  ///
  /// In de, this message translates to:
  /// **'Dieser Nummernbereich ist bereits gesperrt.'**
  String get wildcardDuplicate;

  /// Success message when wildcard rule was added
  ///
  /// In de, this message translates to:
  /// **'Nummernbereich gesperrt'**
  String get wildcardAdded;

  /// Success message when wildcard rule was removed
  ///
  /// In de, this message translates to:
  /// **'Wildcard-Regel entfernt'**
  String get wildcardRemoved;

  /// Error message when the server did not accept a new wildcard rule (offline or server error); the rule was not saved
  ///
  /// In de, this message translates to:
  /// **'Nummernbereich konnte nicht gesperrt werden: PhoneBlock nicht erreichbar. Bitte später erneut versuchen.'**
  String get wildcardAddFailed;

  /// Error message when the server did not accept deleting a wildcard rule (offline or server error); the rule is kept
  ///
  /// In de, this message translates to:
  /// **'Wildcard-Regel konnte nicht entfernt werden: PhoneBlock nicht erreichbar. Bitte später erneut versuchen.'**
  String get wildcardRemoveFailed;

  /// Confirmation dialog text for removing a wildcard rule
  ///
  /// In de, this message translates to:
  /// **'Wildcard-Regel {prefix}* wirklich entfernen?'**
  String confirmRemoveWildcard(String prefix);

  /// Success message when exact number was added to blocklist
  ///
  /// In de, this message translates to:
  /// **'Nummer zur Blacklist hinzugefügt'**
  String get numberAdded;

  /// Title for the comment dialog when adding a wildcard rule
  ///
  /// In de, this message translates to:
  /// **'Kommentar hinzufügen (Optional)'**
  String get addCommentWildcard;

  /// Hint text for the comment field in wildcard dialog
  ///
  /// In de, this message translates to:
  /// **'Warum sperren Sie diesen Nummernbereich?'**
  String get commentHintWildcard;

  /// Button label to proceed to next step in a dialog
  ///
  /// In de, this message translates to:
  /// **'Weiter'**
  String get next;

  /// Button label to add/submit an entry
  ///
  /// In de, this message translates to:
  /// **'Hinzufügen'**
  String get add;

  /// Label shown for calls from numbers on the user's personal blocklist
  ///
  /// In de, this message translates to:
  /// **'Auf deiner Blockliste'**
  String get onPersonalBlocklist;

  /// Rating label shown for calls blocked by a wildcard rule
  ///
  /// In de, this message translates to:
  /// **'Wildcard-Regel'**
  String get wildcardBlocked;

  /// Label shown for calls blocked by a wildcard filter, with the matched prefix
  ///
  /// In de, this message translates to:
  /// **'Filter: {prefix}'**
  String matchedWildcardFilter(String prefix);

  /// Blocklist cache section header in settings
  ///
  /// In de, this message translates to:
  /// **'Blocklist-Cache'**
  String get blocklistCache;

  /// Number of cached blocklist entries
  ///
  /// In de, this message translates to:
  /// **'{count} Nummern'**
  String blocklistCachedEntries(int count);

  /// Subtitle showing when the last blocklist sync happened
  ///
  /// In de, this message translates to:
  /// **'Letzte Synchronisierung: {time}'**
  String blocklistLastSync(String time);

  /// Shown when blocklist has never been synced
  ///
  /// In de, this message translates to:
  /// **'Nie'**
  String get blocklistLastSyncNever;

  /// Relative time in days since last blocklist sync
  ///
  /// In de, this message translates to:
  /// **'vor {count} {count, plural, =1{Tag} other{Tagen}}'**
  String blocklistLastSyncAgoDays(int count);

  /// Relative time in hours since last blocklist sync
  ///
  /// In de, this message translates to:
  /// **'vor {count} {count, plural, =1{Stunde} other{Stunden}}'**
  String blocklistLastSyncAgoHours(int count);

  /// Relative time in minutes since last blocklist sync
  ///
  /// In de, this message translates to:
  /// **'vor {count} {count, plural, =1{Minute} other{Minuten}}'**
  String blocklistLastSyncAgoMinutes(int count);

  /// Relative time in seconds since last blocklist sync
  ///
  /// In de, this message translates to:
  /// **'vor {count} {count, plural, =1{Sekunde} other{Sekunden}}'**
  String blocklistLastSyncAgoSeconds(int count);

  /// Label for blocklist version number
  ///
  /// In de, this message translates to:
  /// **'Version'**
  String get blocklistVersion;

  /// Button to trigger manual blocklist sync
  ///
  /// In de, this message translates to:
  /// **'Jetzt synchronisieren'**
  String get blocklistSyncNow;

  /// Shown while blocklist sync is in progress
  ///
  /// In de, this message translates to:
  /// **'Synchronisiere...'**
  String get blocklistSyncing;

  /// Snackbar message after successful manual sync
  ///
  /// In de, this message translates to:
  /// **'Blocklist-Synchronisierung erfolgreich'**
  String get blocklistSyncSuccess;

  /// Snackbar message after failed manual sync
  ///
  /// In de, this message translates to:
  /// **'Blocklist-Synchronisierung fehlgeschlagen'**
  String get blocklistSyncFailed;

  /// Shows when a number was added to the blacklist or whitelist
  ///
  /// In de, this message translates to:
  /// **'Hinzugefügt: {date}'**
  String personalizedAddedDate(String date);

  /// Settings entry and switch of the country filter that blocks calls from countries not on the allowed list
  ///
  /// In de, this message translates to:
  /// **'Anrufe aus dem Ausland blockieren'**
  String get countryFilterTitle;

  /// Subtitle of the country filter switch
  ///
  /// In de, this message translates to:
  /// **'Nur Anrufe aus den erlaubten Ländern kommen durch.'**
  String get countryFilterDescription;

  /// Settings subtitle when the country filter is switched off
  ///
  /// In de, this message translates to:
  /// **'Aus'**
  String get countryFilterOff;

  /// Heading of the list of countries the country filter lets through
  ///
  /// In de, this message translates to:
  /// **'Erlaubte Länder'**
  String get allowedCountries;

  /// Button that opens the country picker of the country filter
  ///
  /// In de, this message translates to:
  /// **'Land hinzufügen'**
  String get addCountry;

  /// Hint of the search field in the country picker
  ///
  /// In de, this message translates to:
  /// **'Land oder Vorwahl suchen'**
  String get searchCountry;

  /// Picker hint for a calling code that several countries share (e.g. +1): allowing one country allows all of them
  ///
  /// In de, this message translates to:
  /// **'Gilt auch für {countries}'**
  String countrySharedCallingCode(String countries);

  /// Message when the user tries to remove the last allowed country
  ///
  /// In de, this message translates to:
  /// **'Mindestens ein Land muss erlaubt bleiben.'**
  String get countryFilterKeepOne;

  /// Call list label for a call blocked by the country filter
  ///
  /// In de, this message translates to:
  /// **'Länderfilter'**
  String get countryFilterBlocked;

  /// Settings switch: reject calls whose caller number is withheld or missing
  ///
  /// In de, this message translates to:
  /// **'Anrufe mit unterdrückter Nummer blockieren'**
  String get blockHiddenNumbers;

  /// Subtitle of the switch that blocks calls with a withheld number
  ///
  /// In de, this message translates to:
  /// **'Anrufe ohne übermittelte Rufnummer werden abgewiesen.'**
  String get blockHiddenNumbersDescription;

  /// Call list title of a call that came without a caller number
  ///
  /// In de, this message translates to:
  /// **'Unterdrückte Nummer'**
  String get hiddenNumber;

  /// Short call list label (badge) for a call blocked because its number was withheld
  ///
  /// In de, this message translates to:
  /// **'Anonym'**
  String get hiddenNumberBlocked;

  /// Short button on an unknown call in the call list: save the caller as a contact
  ///
  /// In de, this message translates to:
  /// **'Kontakt anlegen'**
  String get addContact;

  /// Title of the dialog that adds a caller to a Fritz!Box phonebook
  ///
  /// In de, this message translates to:
  /// **'Kontakt in der Fritz!Box anlegen'**
  String get addContactTitle;

  /// Label of the contact name field
  ///
  /// In de, this message translates to:
  /// **'Name'**
  String get addContactName;

  /// Error when saving a contact without a name
  ///
  /// In de, this message translates to:
  /// **'Bitte einen Namen eingeben.'**
  String get addContactNameRequired;

  /// Label of the number type selection (home, mobile, work, fax)
  ///
  /// In de, this message translates to:
  /// **'Art der Nummer'**
  String get addContactNumberType;

  /// Phone number type: private landline
  ///
  /// In de, this message translates to:
  /// **'Privat'**
  String get numberTypeHome;

  /// Phone number type: mobile phone
  ///
  /// In de, this message translates to:
  /// **'Mobil'**
  String get numberTypeMobile;

  /// Phone number type: business landline
  ///
  /// In de, this message translates to:
  /// **'Geschäftlich'**
  String get numberTypeWork;

  /// Phone number type: private fax
  ///
  /// In de, this message translates to:
  /// **'Fax privat'**
  String get numberTypeFaxHome;

  /// Phone number type: business fax
  ///
  /// In de, this message translates to:
  /// **'Fax geschäftlich'**
  String get numberTypeFaxWork;

  /// Checkbox: mark the new Fritz!Box contact as important person (VIP)
  ///
  /// In de, this message translates to:
  /// **'Wichtige Person (VIP)'**
  String get addContactVip;

  /// Label of the Fritz!Box phonebook the contact is written to
  ///
  /// In de, this message translates to:
  /// **'Telefonbuch'**
  String get addContactPhonebook;

  /// Button to choose another Fritz!Box phonebook for new contacts
  ///
  /// In de, this message translates to:
  /// **'Ändern'**
  String get addContactChangePhonebook;

  /// Entry of a Fritz!Box phonebook that mirrors an online address book and cannot be written to
  ///
  /// In de, this message translates to:
  /// **'{name} (synchronisiert, schreibgeschützt)'**
  String phonebookReadOnly(String name);

  /// Hint shown with the Fritz!Box phonebook picker
  ///
  /// In de, this message translates to:
  /// **'Bitte das Telefonbuch wählen, in das der Kontakt eingetragen wird.'**
  String get addContactPickPhonebook;

  /// Error: the Fritz!Box refused to write to the chosen phonebook because it mirrors an online address book
  ///
  /// In de, this message translates to:
  /// **'Dieses Telefonbuch ist synchronisiert und schreibgeschützt. Bitte ein anderes wählen.'**
  String get addContactNotWritable;

  /// Error: the remembered Fritz!Box phonebook was deleted or renamed
  ///
  /// In de, this message translates to:
  /// **'Das gespeicherte Telefonbuch gibt es nicht mehr. Bitte erneut wählen.'**
  String get addContactPhonebookMoved;

  /// Error: all Fritz!Box phonebooks are synchronized (read-only)
  ///
  /// In de, this message translates to:
  /// **'Die Fritz!Box hat kein Telefonbuch, in das Kontakte eingetragen werden können.'**
  String get addContactNoWritablePhonebook;

  /// Error: the list of Fritz!Box phonebooks or online address books could not be read
  ///
  /// In de, this message translates to:
  /// **'Die Telefonbücher der Fritz!Box konnten nicht gelesen werden. Bitte später erneut versuchen.'**
  String get addContactPhonebooksUnreadable;

  /// Error when writing a contact to the Fritz!Box failed
  ///
  /// In de, this message translates to:
  /// **'Kontakt konnte nicht angelegt werden: {error}'**
  String addContactError(String error);

  /// Confirmation after a contact was written to the Fritz!Box
  ///
  /// In de, this message translates to:
  /// **'{name} wurde ins Telefonbuch der Fritz!Box eingetragen.'**
  String contactAdded(String name);

  /// Error when adding a contact for a Fritz!Box call while the Fritz!Box cannot be reached
  ///
  /// In de, this message translates to:
  /// **'Fritz!Box nicht erreichbar. Kontakte für Fritz!Box-Anrufe können nur im Heimnetz angelegt werden.'**
  String get fritzboxNotReachableForContact;

  /// Error when no app on the phone can create a new contact
  ///
  /// In de, this message translates to:
  /// **'Keine Kontakte-App gefunden, mit der der Kontakt angelegt werden kann.'**
  String get noContactsApp;
}

class _AppLocalizationsDelegate
    extends LocalizationsDelegate<AppLocalizations> {
  const _AppLocalizationsDelegate();

  @override
  Future<AppLocalizations> load(Locale locale) {
    return SynchronousFuture<AppLocalizations>(lookupAppLocalizations(locale));
  }

  @override
  bool isSupported(Locale locale) => <String>[
        'ar',
        'da',
        'de',
        'el',
        'en',
        'es',
        'fr',
        'it',
        'nb',
        'nl',
        'pl',
        'sv',
        'uk',
        'zh'
      ].contains(locale.languageCode);

  @override
  bool shouldReload(_AppLocalizationsDelegate old) => false;
}

AppLocalizations lookupAppLocalizations(Locale locale) {
  // Lookup logic when only language code is specified.
  switch (locale.languageCode) {
    case 'ar':
      return AppLocalizationsAr();
    case 'da':
      return AppLocalizationsDa();
    case 'de':
      return AppLocalizationsDe();
    case 'el':
      return AppLocalizationsEl();
    case 'en':
      return AppLocalizationsEn();
    case 'es':
      return AppLocalizationsEs();
    case 'fr':
      return AppLocalizationsFr();
    case 'it':
      return AppLocalizationsIt();
    case 'nb':
      return AppLocalizationsNb();
    case 'nl':
      return AppLocalizationsNl();
    case 'pl':
      return AppLocalizationsPl();
    case 'sv':
      return AppLocalizationsSv();
    case 'uk':
      return AppLocalizationsUk();
    case 'zh':
      return AppLocalizationsZh();
  }

  throw FlutterError(
      'AppLocalizations.delegate failed to load unsupported locale "$locale". This is likely '
      'an issue with the localizations generation tool. Please file an issue '
      'on GitHub with a reproducible sample app and the gen-l10n configuration '
      'that was used.');
}
