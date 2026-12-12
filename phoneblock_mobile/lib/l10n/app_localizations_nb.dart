// ignore: unused_import
import 'package:intl/intl.dart' as intl;
import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for Norwegian Bokmål (`nb`).
class AppLocalizationsNb extends AppLocalizations {
  AppLocalizationsNb([String locale = 'nb']) : super(locale);

  @override
  String get mailboxForwardingTitle => 'Postkasse ved blokkerte anrop';

  @override
  String get mailboxForwardingSubtitle =>
      'Kontroller eller endre videresending ved opptatt';

  @override
  String get mailboxForwardingExplanation =>
      'PhoneBlock avviser anrop fra blokkerte numre. Mobilnettet ditt melder da at linjen er opptatt til den som ringer, og videresender eventuelt anropet til telefonsvareren din.';

  @override
  String get mailboxForwardingTradeoff =>
      'Hvis du bare deaktiverer viderekobling ved opptatt, forblir viderekoblingene ved ikke-svar og utilgjengelighet uendret. Også innringere som du selv avviser, hører da at linjen er opptatt og kommer ikke til telefonsvareren.';

  @override
  String get mailboxForwardingReminder =>
      'Før du deaktiverer videresendingen, må du sjekke statusen og notere deg postkassenummeret som vises. Du kan lagre det nedenfor for senere å aktivere videresendingen igjen. Knappene åpner telefonappen med den riktige koden; trykk der på «Ring».';

  @override
  String get mailboxCheckStatus => 'Sjekk status';

  @override
  String get mailboxDisableBusy => 'Deaktiver videresending ved opptatt';

  @override
  String get mailboxEnableBusy => 'Slå på igjen (angre)';

  @override
  String get mailboxFallbackTitle =>
      'Hvis videresendelsen ikke kan slås på igjen';

  @override
  String get mailboxNumberHint => 'Postkassenummer fra «Sjekk status»';

  @override
  String get mailboxNumberInvalid =>
      'Angi kun sifre og eventuelt et innledende +.';

  @override
  String get mailboxEnableWithNumber => 'Aktiver med postkassenummer';

  @override
  String get mailboxCarrierHint =>
      'Kodene fungerer i de fleste GSM- og LTE-nettverk. Noen operatører bruker andre koder. Ta kontakt med operatøren din om nødvendig.';

  @override
  String get mailboxSmsHint =>
      'Mange operatører lar deg også slå av SMS-meldinger om ubesvarte anrop uten beskjed i innstillingene for telefonsvareren.';

  @override
  String get mailboxFaq => 'Mer informasjon på PhoneBlock';

  @override
  String get mailboxDialerError => 'Telefon-appen kunne ikke åpnes.';

  @override
  String get mailboxLinkError => 'Nettsiden kunne ikke åpnes.';

  @override
  String get mailboxStorageError =>
      'Det var ikke mulig å lagre eller laste inn postkassenummeret.';

  @override
  String get appTitle => 'PhoneBlock Mobile';

  @override
  String get settings => 'Innstillinger';

  @override
  String get deleteAll => 'Slett alle';

  @override
  String get noCallsYet => 'Ingen samtaler filtrert ennå';

  @override
  String get noCallsDescription =>
      'PhoneBlock screener automatisk innkommende anrop og blokkerer SPAM-anrop.';

  @override
  String get blocked => 'Sperret';

  @override
  String get accepted => 'Godkjent';

  @override
  String get notBlocked => 'Ikke blokkert';

  @override
  String get missed => 'Bommet';

  @override
  String votes(int count) {
    return '$count stemmer';
  }

  @override
  String get viewOnPhoneBlock => 'Vis på PhoneBlock';

  @override
  String get confirmDeleteAll => 'Slette alle filtrerte anrop?';

  @override
  String get confirmDeleteAllMessage =>
      'Denne handlingen kan ikke gjøres ugjort.';

  @override
  String get cancel => 'Avbryt';

  @override
  String get delete => 'Slett';

  @override
  String get settingsTitle => 'Innstillinger';

  @override
  String get callScreening => 'Filtrering av anrop';

  @override
  String get minSpamReports => 'Minimalt med SPAM-meldinger';

  @override
  String minSpamReportsDescription(int count) {
    return 'Numrene er blokkert fra og med $count meldinger';
  }

  @override
  String get blockNumberRanges => 'Blokknummerområder';

  @override
  String get blockNumberRangesDescription =>
      'Blokker områder med mange SPAM-meldinger';

  @override
  String get minSpamReportsInRange => 'Minimalt med SPAM-meldinger i området';

  @override
  String minSpamReportsInRangeDescription(int count) {
    return 'Områder er blokkert fra og med $count meldinger';
  }

  @override
  String get about => 'Om';

  @override
  String get version => 'Versjon';

  @override
  String get developer => 'Utvikler';

  @override
  String get developerName => 'Bernhard Haumacher';

  @override
  String get diagnosticLog => 'Diagnostisk protokoll';

  @override
  String get diagnosticLogShare => 'Del';

  @override
  String get diagnosticLogClear => 'Slett';

  @override
  String get diagnosticLogRefresh => 'Oppdater';

  @override
  String get diagnosticLogEmpty => 'Loggen er tom.';

  @override
  String get diagnosticLogReadError =>
      '(Loggfilen er for øyeblikket ikke lesbar)';

  @override
  String get diagnosticLogClearConfirmTitle => 'Slett logg?';

  @override
  String get diagnosticLogClearConfirmBody =>
      'Alle oppføringer i diagnoseloggen fjernes.';

  @override
  String get diagnosticLogShareSubject => 'PhoneBlock-diagnoseprotokoll';

  @override
  String get website => 'Nettsted';

  @override
  String get websiteUrl => 'phoneblock.net';

  @override
  String get sourceCode => 'Kildekode';

  @override
  String get sourceCodeLicense => 'Åpen kildekode (GPL-3.0)';

  @override
  String get reportProblem => 'Rapporter et problem';

  @override
  String get reportProblemSubtitle => 'GitHub-problemer';

  @override
  String get aboutDescription =>
      'PhoneBlock er et åpen kildekode-prosjekt uten sporing og uten reklame. Tjenesten finansieres av donasjoner.';

  @override
  String get donate => 'Donasjoner';

  @override
  String pendingCallsNotification(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count nye filtrerte anrop',
      one: '1 nytt filtrert anrop',
    );
    return '$_temp0';
  }

  @override
  String get tapToOpen => 'Trykk for å åpne appen';

  @override
  String get setupWelcome => 'Velkommen til PhoneBlock Mobile';

  @override
  String get setupPermissionsRequired => 'Nødvendige autorisasjoner';

  @override
  String get grantPermission => 'Gi tillatelse';

  @override
  String get continue_ => 'Videre';

  @override
  String get finish => 'Klar';

  @override
  String get loginRequired => 'PhoneBlock-registrering';

  @override
  String get loginToPhoneBlock => 'Registrer deg med PhoneBlock';

  @override
  String get verifyingLogin => 'Registreringen vil bli sjekket...';

  @override
  String get loginFailed => 'Innlogging mislyktes';

  @override
  String get loginSuccess => 'Registrering vellykket!';

  @override
  String get reportAsLegitimate => 'Rapporter som legitim';

  @override
  String get reportAsSpam => 'Rapporter som SPAM';

  @override
  String get viewOnPhoneBlockMenu => 'Vis på PhoneBlock';

  @override
  String get copyNumber => 'Kopi nummer';

  @override
  String get numberCopied => 'Nummer kopiert til utklippstavlen';

  @override
  String get deleteCall => 'Slett';

  @override
  String get report => 'Rapport';

  @override
  String get notLoggedIn => 'Ikke registrert. Vennligst logg inn.';

  @override
  String reportedAsLegitimate(String phoneNumber) {
    return '$phoneNumber rapportert som legitimt';
  }

  @override
  String reportError(String error) {
    return 'Feil ved rapportering: $error';
  }

  @override
  String get numberRejectedByServer =>
      'Nummeret ble ikke akseptert av serveren. Vennligst sjekk formatet.';

  @override
  String reportedAsSpam(String phoneNumber) {
    return '$phoneNumber rapportert som SPAM';
  }

  @override
  String get selectSpamCategory => 'Velg SPAM-kategori';

  @override
  String get errorDeletingAllCalls => 'Feil ved sletting av alle anrop';

  @override
  String get errorDeletingCall => 'Feil ved avbrytelse av anropet';

  @override
  String get notLoggedInShort => 'Ikke registrert';

  @override
  String get errorOpeningPhoneBlock => 'Feil ved åpning av PhoneBlock.';

  @override
  String get permissionNotGranted => 'Autorisasjon er ikke gitt.';

  @override
  String get setupTitle => 'PhoneBlock Mobile - Oppsett';

  @override
  String get welcome => 'Velkommen til';

  @override
  String get connectPhoneBlockAccount => 'Koble til PhoneBlock-konto';

  @override
  String get permissions => 'Autorisasjoner';

  @override
  String get allowCallFiltering => 'Tillat at anrop filtreres';

  @override
  String get done => 'Klar';

  @override
  String get setupComplete => 'Installasjonen er fullført';

  @override
  String get minReportsCount => 'Minimum antall meldinger';

  @override
  String callsBlockedAfterReports(int count) {
    return 'Anrop er blokkert fra $count meldinger';
  }

  @override
  String rangesBlockedAfterReports(int count) {
    return 'Områder er blokkert fra og med $count meldinger';
  }

  @override
  String get welcomeMessage =>
      'Velkommen til PhoneBlock Mobile!\n\nDenne appen hjelper deg med å blokkere spam-anrop automatisk. Du trenger en gratis konto hos PhoneBlock.net.\n\nKoble til PhoneBlock-kontoen din for å fortsette:';

  @override
  String get connectToPhoneBlock => 'Koble deg til PhoneBlock';

  @override
  String get connectedToPhoneBlock => 'Tilkoblet med PhoneBlock';

  @override
  String get accountConnectedSuccessfully => '✓ Konto vellykket tilkoblet';

  @override
  String get permissionsMessage =>
      'For å automatisk blokkere spam-anrop krever PhoneBlock Mobile autorisasjon til å sjekke innkommende anrop.\n\nDenne autorisasjonen er nødvendig for at appen skal fungere:';

  @override
  String get permissionGranted => 'Tillatelse gitt';

  @override
  String get permissionGrantedSuccessfully =>
      '✓ Autorisasjon vellykket innvilget';

  @override
  String get setupCompleteMessage =>
      'Installasjonen er fullført!\n\nPhoneBlock Mobile er nå klar til å blokkere spam-anrop. Appen screener automatisk innkommende anrop og blokkerer kjente spamnumre basert på PhoneBlock-databasen.\n\nTrykk på \"Ferdig\" for å gå til hovedvisningen.';

  @override
  String get verifyingLoginTitle => 'Sjekk innlogging';

  @override
  String get loginSuccessMessage => 'Innlogging vellykket!';

  @override
  String get redirectingToSetup => 'Videresending til anlegget...';

  @override
  String tokenVerificationFailed(String error) {
    return 'Token-verifisering mislyktes: $error';
  }

  @override
  String get backToSetup => 'Tilbake til anlegget';

  @override
  String get tokenBeingVerified => 'Token er sjekket...';

  @override
  String get failedToOpenPhoneBlock => 'PhoneBlock kunne ikke åpnes.';

  @override
  String get ratingLegitimate => 'Legitime';

  @override
  String get ratingAdvertising => 'Reklame';

  @override
  String get ratingSpam => 'SPAM';

  @override
  String get ratingPingCall => 'Ping-anrop';

  @override
  String get ratingGamble => 'Konkurranse';

  @override
  String get ratingFraud => 'Bedrageri';

  @override
  String get ratingPoll => 'Spørreundersøkelse';

  @override
  String get noLoginTokenReceived => 'Ingen påloggingstoken mottatt.';

  @override
  String get settingSaved => 'Innstilling lagret';

  @override
  String get errorSaving => 'Feil ved lagring';

  @override
  String ratePhoneNumber(String phoneNumber) {
    return 'Takst $phoneNumber';
  }

  @override
  String reportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count klager',
      one: '1 klage',
    );
    return '$_temp0';
  }

  @override
  String rangeReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Klager i tallområdet',
      one: '1 Klage i nummerserien',
    );
    return '$_temp0';
  }

  @override
  String legitimateReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Legitime meldinger',
      one: '1 Legitim melding',
    );
    return '$_temp0';
  }

  @override
  String get noReports => 'Ingen meldinger';

  @override
  String todayTime(String time) {
    return 'I dag, $time';
  }

  @override
  String yesterdayTime(String time) {
    return 'I går, $time';
  }

  @override
  String get callHistoryRetention => 'Lagring av anropshistorikk';

  @override
  String retentionPeriodDescription(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: 'Behold samtaler $days dager',
      one: 'Behold samtaler 1 dag',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfinite => 'Behold alle samtaler';

  @override
  String retentionDays(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: '$days dager',
      one: '1 dag',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfiniteOption => 'Ubegrenset';

  @override
  String get addCommentSpam => 'Legg til kommentar (valgfritt)';

  @override
  String get commentHintSpam =>
      'Hvorfor er dette spam? Hva handlet samtalen om? Vennligst vær høflig.';

  @override
  String get addCommentLegitimate => 'Legg til kommentar (valgfritt)';

  @override
  String get commentHintLegitimate =>
      'Hvorfor er dette legitimt? Hvem ringte deg? Vennligst vær høflig.';

  @override
  String get serverSettings => 'Serverinnstillinger';

  @override
  String get serverSettingsDescription =>
      'Administrer innstillingene for PhoneBlock-kontoen din';

  @override
  String get searchNumber => 'Søk nummer';

  @override
  String get searchPhoneNumber => 'Søk etter telefonnummer';

  @override
  String get enterPhoneNumber => 'Skriv inn telefonnummer';

  @override
  String get phoneNumberHint => 'f.eks. +49 123 456789';

  @override
  String get search => 'Søk';

  @override
  String get invalidPhoneNumber =>
      'Vennligst skriv inn et gyldig telefonnummer';

  @override
  String get blacklistTitle => 'Svarteliste';

  @override
  String get blacklistDescription => 'Nummer som er blokkert av deg';

  @override
  String get whitelistTitle => 'Hviteliste';

  @override
  String get whitelistDescription => 'Numre du har merket som legitime';

  @override
  String get blacklistEmpty => 'Svartelisten din er tom';

  @override
  String get whitelistEmpty => 'Hvitelisten din er tom';

  @override
  String get blacklistEmptyHelp =>
      'Legg til numre ved å rapportere uønskede anrop som søppelpost.';

  @override
  String get whitelistEmptyHelp =>
      'Legg til numre ved å rapportere blokkerte anrop som legitime.';

  @override
  String get errorLoadingList => 'Feil ved innlasting av listen';

  @override
  String get numberRemovedFromList => 'Antall fjernet';

  @override
  String get errorRemovingNumber => 'Feil ved fjerning av nummeret';

  @override
  String get confirmRemoval => 'Bekreft fjerning';

  @override
  String confirmRemoveFromBlacklist(Object phone) {
    return 'Fjerne $phone fra svartelisten?';
  }

  @override
  String confirmRemoveFromWhitelist(Object phone) {
    return 'Fjerne $phone fra hvitelisten?';
  }

  @override
  String get remove => 'Fjern';

  @override
  String get retry => 'Prøv igjen';

  @override
  String get editComment => 'Rediger kommentar';

  @override
  String get commentLabel => 'Kommentar';

  @override
  String get commentHint => 'Legg til en merknad til dette nummeret';

  @override
  String get save => 'Spar';

  @override
  String get commentUpdated => 'Kommentar oppdatert';

  @override
  String get errorUpdatingComment => 'Feil ved oppdatering av kommentaren';

  @override
  String get notificationsTitle => 'Varsler';

  @override
  String get notificationsDescription => 'Vis varsler om filtrerte anrop';

  @override
  String get appearance => 'Utseende';

  @override
  String get themeMode => 'Design';

  @override
  String get themeModeDescription => 'Velg et lyst eller mørkt design';

  @override
  String get themeModeSystem => 'Systemstandard';

  @override
  String get themeModeLight => 'Lys';

  @override
  String get themeModeDark => 'Mørk';

  @override
  String get experimentalFeatures => 'Eksperimentelle funksjoner';

  @override
  String get answerbotFeature => 'Telefonsvarer (Answerbot)';

  @override
  String get answerbotFeatureDescription =>
      'Eksperimentelt: Administrer SPAM-svareren for Fritz!Box i appen';

  @override
  String get answerbotMenuTitle => 'Telefonsvarer';

  @override
  String get answerbotMenuDescription => 'Administrer SPAM-telefonsvarer';

  @override
  String potentialSpamLabel(String rating) {
    return 'Mistenkelig: $rating';
  }

  @override
  String get statistics => 'Statistikk';

  @override
  String get blockedCallsCount => 'Blokkerte anrop';

  @override
  String get suspiciousCallsCount => 'Mistenkelige samtaler';

  @override
  String get fritzboxTitle => 'Fritz!Box';

  @override
  String get fritzboxConnected => 'Tilkoblet og beskyttet';

  @override
  String get fritzboxConnectedPlain => 'Tilkoblet';

  @override
  String get fritzboxOffline => 'Ikke tilgjengelig';

  @override
  String get fritzboxError => 'Feil i tilkoblingen';

  @override
  String get fritzboxNotConfiguredShort => 'Ikke satt opp';

  @override
  String get fritzboxNotConfigured => 'Ingen Fritz!Box satt opp';

  @override
  String get fritzboxNotConfiguredDescription =>
      'Koble til Fritz!Box for å se samtaler fra fasttelefonen din.';

  @override
  String get fritzboxConnect => 'Koble til Fritz!Box';

  @override
  String get fritzboxDisconnect => 'Koble fra Fritz!Box';

  @override
  String get fritzboxDisconnectTitle => 'Koble fra Fritz!-boksen?';

  @override
  String get fritzboxDisconnectMessage =>
      'Lagrede anrop og tilgangsdata slettes.';

  @override
  String get fritzboxSyncNow => 'Synkroniser nå';

  @override
  String get fritzboxSyncDescription => 'Hente samtalelisten fra Fritz!';

  @override
  String get fritzboxLogKnownCallers => 'Registrer kjente innringere';

  @override
  String get fritzboxLogKnownCallersDescription =>
      'Vis også samtaler fra numre i Fritz!Box-telefonboken i samtalelisten';

  @override
  String get fritzboxCallFilter => 'Filtrer samtalelisten';

  @override
  String get fritzboxCallFilterAll => 'Alle samtaler';

  @override
  String get fritzboxCallFilterTo => 'Samtaler til';

  @override
  String get fritzboxCallFilterBy => 'Mottatt av';

  @override
  String get fritzboxCallFilterMobile => 'Mobiltelefon';

  @override
  String get fritzboxCallFilterMissed => 'Ubesvart';

  @override
  String get fritzboxCallFilterHint =>
      'Hvis det ikke er valgt noe i en gruppe, vises alle samtaler.';

  @override
  String get fritzboxCallFilterGone => 'Finnes ikke lenger i Fritz!Box';

  @override
  String get fritzboxCallFilterRefused =>
      'Fritz!Box har avvist forespørselen om telefonnumre og enheter.';

  @override
  String get fritzboxCallFilterFailed =>
      'Det var ikke mulig å hente inn telefonnumre og enheter fra Fritz!Box.';

  @override
  String get fritzboxCallFilterFallback =>
      'Oppføringene fra tidligere samtaler vises.';

  @override
  String get callListFiltered => 'Filtrert';

  @override
  String get callListChangeFilter => 'Endre filter';

  @override
  String get callListNoMatchingCalls => 'Ingen samtaler for dette filteret.';

  @override
  String fritzboxSyncComplete(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count nye anrop synkronisert',
      one: '1 ny samtale synkronisert',
      zero: 'Ingen nye samtaler',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxSyncError => 'Feil under synkronisering';

  @override
  String get fritzboxVersion => 'FRITZ!OS-versjon';

  @override
  String get fritzboxHost => 'Adresse';

  @override
  String get fritzboxCachedCalls => 'Lagrede anrop';

  @override
  String get fritzboxLastSync => 'Siste synkronisering';

  @override
  String get fritzboxJustNow => 'Akkurat nå';

  @override
  String fritzboxMinutesAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Før $count minutter',
      one: '1 minutt siden',
    );
    return '$_temp0';
  }

  @override
  String fritzboxHoursAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count timer siden',
      one: '1 time siden',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxWizardTitle => 'Koble til Fritz!Box';

  @override
  String get fritzboxStepDetection => 'Finn Fritz!Box';

  @override
  String get fritzboxStepDetectionSubtitle => 'Automatisk søk i nettverket';

  @override
  String get fritzboxStepLogin => 'Logg inn';

  @override
  String get fritzboxStepLoginSubtitle => 'Angi tilgangsdata';

  @override
  String get fritzboxSearching => 'Søk etter Fritz!Box...';

  @override
  String get fritzboxNotFound => 'Fritz!Box ble ikke funnet';

  @override
  String get fritzboxNotFoundDescription =>
      'Fritz!Box ble ikke funnet automatisk. Vennligst skriv inn adressen manuelt.';

  @override
  String get fritzboxHostLabel => 'Fritz!Box-adresse';

  @override
  String get fritzboxRetrySearch => 'Søk igjen';

  @override
  String get fritzboxManualConnect => 'Koble til';

  @override
  String get fritzboxEnterAddressManually => 'Angi adresse manuelt';

  @override
  String get fritzboxInvalidAddress =>
      'Ugyldig adresse. Vennligst oppgi en IP-adresse eller et vertsnavn.';

  @override
  String get fritzboxChooseDevice =>
      'Flere enheter funnet. Velg din Fritz!Box.';

  @override
  String get localNetworkRationale =>
      'For å finne Fritz!Boxen og kommunisere med den, trenger PhoneBlock tilgang til hjemmenettverket ditt.';

  @override
  String get localNetworkAllow => 'Tillat tilgang';

  @override
  String get localNetworkDenied =>
      'Tilgang til hjemmenettverket er ikke tillatt';

  @override
  String get localNetworkOpenSettings => 'Åpne innstillinger';

  @override
  String get fritzboxLoginDescription =>
      'Skriv inn dine Fritz!Box-tilgangsdata. Du finner dem i Fritz!Box-brukergrensesnittet under System > Fritz!Box-bruker.';

  @override
  String get fritzboxShowUsername => 'Skriv inn brukernavn';

  @override
  String get fritzboxShowUsernameHint => 'Standardbrukeren brukes normalt';

  @override
  String get fritzboxUsernameLabel => 'Brukernavn';

  @override
  String get fritzboxPasswordLabel => 'Passord';

  @override
  String get fritzboxCredentialsNote =>
      'Tilgangsdataene dine lagres sikkert på enheten din.';

  @override
  String get fritzboxTestAndSave => 'Testing og lagring';

  @override
  String get fritzboxConnectionFailed =>
      'Tilkoblingen mislyktes. Vennligst sjekk tilgangsdataene.';

  @override
  String get fritzboxFillAllFields => 'Vennligst fyll ut alle feltene.';

  @override
  String get fritzboxOfflineBanner =>
      'Fritz!-boksen er ikke tilgjengelig - vis lagrede anrop';

  @override
  String get sourceMobile => 'Mobil';

  @override
  String get sourceFritzbox => 'Fritz!Box';

  @override
  String get fritzboxStepBlocklist => 'Beskyttelse mot søppelpost';

  @override
  String get fritzboxStepBlocklistSubtitle => 'Sett opp blokkeringsliste';

  @override
  String get fritzboxBlocklistDescription =>
      'Velg hvordan Fritz!Box skal beskyttes mot spam-anrop.';

  @override
  String get fritzboxCardDavTitle => 'CardDAV-blokkliste';

  @override
  String get fritzboxCardDavDescription =>
      'Fritz!Box synkroniserer blokkeringslisten direkte med PhoneBlock. Anbefales for FRITZ!OS 7.20+.';

  @override
  String get fritzboxSkipBlocklist => 'Sette opp senere';

  @override
  String get fritzboxSkipBlocklistDescription =>
      'Du kan aktivere spam-beskyttelse senere i innstillingene.';

  @override
  String get fritzboxVersionTooOldForCardDav =>
      'CardDAV krever FRITZ!OS 7.20 eller nyere. Fritz!Boxen din har en eldre versjon.';

  @override
  String get fritzboxFinishSetup => 'Fullfør oppsettet';

  @override
  String get fritzboxPhoneBlockNotLoggedIn =>
      'Vennligst logg inn på PhoneBlock først.';

  @override
  String get fritzboxCannotGetUsername =>
      'PhoneBlock-brukernavnet kunne ikke hentes.';

  @override
  String get fritzboxBlocklistConfigFailed =>
      'Blokkliste kunne ikke settes opp.';

  @override
  String get fritzboxNeedsSettingsRight =>
      'For dette trenger Fritz!Box-brukeren rettigheten «FRITZ!Box-innstillinger».';

  @override
  String get fritzboxCardDavStatus => 'CardDAV-status';

  @override
  String get fritzboxCardDavStatusSynced => 'Synkronisert';

  @override
  String get fritzboxCardDavStatusPending => 'Synkronisering avventes';

  @override
  String get fritzboxCardDavStatusError => 'Synkroniseringsfeil';

  @override
  String get fritzboxCardDavStatusDisabled => 'Deaktivert';

  @override
  String get fritzboxCardDavNote =>
      'Fritz!Box synkroniserer telefonkatalogen én gang i døgnet ved midnatt.';

  @override
  String get fritzboxBlocklistMode => 'Modus for beskyttelse mot spam';

  @override
  String get fritzboxBlocklistModeCardDav =>
      'CardDAV (automatisk synkronisering)';

  @override
  String get fritzboxBlocklistModeNone => 'Ikke aktivert';

  @override
  String get fritzboxEnableCardDav => 'Aktiver CardDAV';

  @override
  String get fritzboxEnableCardDavDescription =>
      'Synkroniser spamblokklisten direkte med Fritz!Box';

  @override
  String get fritzboxCardDavEnabled => 'CardDAV-blokkliste aktivert';

  @override
  String get fritzboxDisableCardDav => 'Fjern blokkeringslisten';

  @override
  String get fritzboxDisableCardDavTitle => 'Fjerne blokkeringsliste?';

  @override
  String get fritzboxDisableCardDavMessage =>
      'Blokklisten er fjernet fra Fritz!';

  @override
  String get fritzboxDisable => 'Fjern';

  @override
  String get fritzboxCardDavDisabled => 'Sperreliste fjernet';

  @override
  String get fritzboxAnswerbotTitle => 'Telefonsvarer';

  @override
  String get fritzboxAnswerbotActive => 'Telefonsvarer aktiv';

  @override
  String get fritzboxAnswerbotPaused => 'Telefonsvareren er satt på pause';

  @override
  String get fritzboxAnswerbotNotRegistered =>
      'Telefonsvareren er ikke tilkoblet';

  @override
  String get fritzboxAnswerbotEnabling => 'Aktiver telefonsvareren...';

  @override
  String get fritzboxAnswerbotDescription =>
      'SPAM-anrop besvares automatisk av PhoneBlock-telefonsvareren.';

  @override
  String get fritzboxEnableAnswerbot => 'Aktiver telefonsvareren';

  @override
  String get fritzboxEnableAnswerbotDescription =>
      'Få SPAM-anrop automatisk besvart av PhoneBlock-telefonsvareren';

  @override
  String get fritzboxDisableAnswerbot => 'Fjern telefonsvareren';

  @override
  String get fritzboxDisableAnswerbotTitle => 'Fjerne telefonsvareren?';

  @override
  String get fritzboxDisableAnswerbotMessage =>
      'PhoneBlock-telefonsvareren fjernes fra Fritz!Box og deaktiveres på serveren.';

  @override
  String get fritzboxAnswerbotEnabled => 'Telefonsvareren er aktivert';

  @override
  String get fritzboxAnswerbotDisabled => 'Telefonsvareren er deaktivert';

  @override
  String get fritzboxAnswerbotSetupFailed =>
      'Telefonsvareren kunne ikke settes opp.';

  @override
  String get fritzboxAnswerbotStepCreating => 'Opprett telefonsvarer...';

  @override
  String get fritzboxAnswerbotStepDetecting => 'Sjekk ekstern tilgang...';

  @override
  String get fritzboxAnswerbotStepDynDns => 'Konfigurere DynDNS ...';

  @override
  String get fritzboxAnswerbotStepWaitingDynDns =>
      'Venter på DynDNS-registrering...';

  @override
  String get fritzboxAnswerbotStepSip => 'Registrer SIP-enhet...';

  @override
  String get fritzboxAnswerbotStepInternetAccess =>
      'Aktiver Internett-tilgang...';

  @override
  String get fritzboxAnswerbotStepEnabling => 'Aktiver telefonsvareren...';

  @override
  String get fritzboxAnswerbotStepWaiting => 'Venter på registrering...';

  @override
  String get fritzboxAnswerbotSetupTitle => 'Sette opp en telefonsvarer';

  @override
  String get fritzboxAnswerbotSetupSuccess =>
      'Telefonsvareren er nå satt opp og er aktiv.';

  @override
  String fritzboxAnswerbotSetupErrorDetail(String error) {
    return 'Feil: $error';
  }

  @override
  String get fritzboxAnswerbotStepSecondFactor =>
      'Vennligst bekreft tilgangen på Fritz!Box...';

  @override
  String get fritzboxSecondFactorButton =>
      'Trykk på en hvilken som helst knapp på Fritz!Box';

  @override
  String fritzboxSecondFactorDtmf(String code) {
    return 'Eller slå $code på en tilkoblet telefon';
  }

  @override
  String get fritzboxAnswerbotSettings => 'Answerbot-innstillinger';

  @override
  String get wildcardRulesHeader => 'Regler for jokertegn';

  @override
  String get blockedNumbersHeader => 'Blokkerte numre';

  @override
  String get addNumber => 'Legg til nummer';

  @override
  String get phoneNumberLabel => 'Telefonnummer';

  @override
  String get wildcardToggle => 'Blokknummerområde';

  @override
  String get wildcardOnlyBlacklist =>
      'Jokertegn (*) kan kun brukes i svartelisten.';

  @override
  String get wildcardHint =>
      'Blokkerer alle numre som begynner med dette prefikset';

  @override
  String get wildcardTooShort =>
      'Prefikset må inneholde minst én landskode (f.eks. +43)';

  @override
  String get wildcardInvalidFormat =>
      'Ugyldig nummerformat. Vennligst bruk en internasjonal kode (f.eks. +43 eller 0043).';

  @override
  String get wildcardDuplicate => 'Denne nummerserien er allerede blokkert.';

  @override
  String get wildcardAdded => 'Nummerområde blokkert';

  @override
  String get wildcardRemoved => 'Jokertegn-regel fjernet';

  @override
  String get wildcardAddFailed =>
      'Det var ikke mulig å sperre nummerområdet: PhoneBlock er utilgjengelig. Prøv igjen senere.';

  @override
  String get wildcardRemoveFailed =>
      'Jokertegnregelen kunne ikke fjernes: PhoneBlock er utilgjengelig. Prøv igjen senere.';

  @override
  String confirmRemoveWildcard(String prefix) {
    return 'Virkelig fjerne jokertegnregel $prefix*?';
  }

  @override
  String get numberAdded => 'Nummer lagt til på svartelisten';

  @override
  String get addCommentWildcard => 'Legg til kommentar (valgfritt)';

  @override
  String get commentHintWildcard => 'Hvorfor blokkerer du denne nummerserien?';

  @override
  String get next => 'Videre';

  @override
  String get add => 'Legg til';

  @override
  String get onPersonalBlocklist => 'På blokkeringslisten din';

  @override
  String get wildcardBlocked => 'Jokerregel';

  @override
  String matchedWildcardFilter(String prefix) {
    return 'Filter: $prefix';
  }

  @override
  String get blocklistCache => 'Cache for blokkeringslister';

  @override
  String blocklistCachedEntries(int count) {
    return '$count tall';
  }

  @override
  String blocklistLastSync(String time) {
    return 'Siste synkronisering';
  }

  @override
  String get blocklistLastSyncNever => 'Aldri';

  @override
  String blocklistLastSyncAgoDays(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Dager',
      one: 'Dag',
    );
    return 'før $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoHours(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Timer',
      one: 'Time',
    );
    return 'før $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoMinutes(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'minutter',
      one: 'Minutt',
    );
    return 'før $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoSeconds(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Sekunder',
      one: 'Andre',
    );
    return 'før $count $_temp0';
  }

  @override
  String get blocklistVersion => 'Versjon';

  @override
  String get blocklistSyncNow => 'Synkroniser nå';

  @override
  String get blocklistSyncing => 'Synkroniser...';

  @override
  String get blocklistSyncSuccess => 'Synkronisering av blokkliste vellykket';

  @override
  String get blocklistSyncFailed =>
      'Synkronisering av blokkeringslisten mislyktes';

  @override
  String personalizedAddedDate(String date) {
    return 'Lagt til: $date';
  }

  @override
  String get countryFilterTitle => 'Blokkere samtaler fra utlandet';

  @override
  String get countryFilterDescription =>
      'Bare samtaler fra de tillatte landene slippes gjennom.';

  @override
  String get countryFilterOff => 'Av';

  @override
  String get allowedCountries => 'Tillatte land';

  @override
  String get addCountry => 'Legg til land';

  @override
  String get searchCountry => 'Søk etter land eller retningsnummer';

  @override
  String countrySharedCallingCode(String countries) {
    return 'Gjelder også for $countries';
  }

  @override
  String get countryFilterKeepOne => 'Minst ett land må forbli tillatt.';

  @override
  String get countryFilterBlocked => 'Landfilter';

  @override
  String get blockHiddenNumbers => 'Blokker anrop med skjult nummer';

  @override
  String get blockHiddenNumbersDescription =>
      'Anrop uten oppgitt nummer avvises.';

  @override
  String get hiddenNumber => 'Skjult nummer';

  @override
  String get hiddenNumberBlocked => 'Anonym';

  @override
  String get addContact => 'Opprett kontakt';

  @override
  String get addContactTitle => 'Opprett kontakt i Fritz!Box';

  @override
  String get addContactName => 'Navn';

  @override
  String get addContactNameRequired => 'Vennligst oppgi et navn.';

  @override
  String get addContactNumberType => 'Nummertype';

  @override
  String get numberTypeHome => 'Privat';

  @override
  String get numberTypeMobile => 'Mobil';

  @override
  String get numberTypeWork => 'Forretningsbruk';

  @override
  String get numberTypeFaxHome => 'Privat faks';

  @override
  String get numberTypeFaxWork => 'Faks for forretningsbruk';

  @override
  String get addContactVip => 'Viktig person (VIP)';

  @override
  String get addContactPhonebook => 'Telefonbok';

  @override
  String get addContactChangePhonebook => 'Endre';

  @override
  String phonebookReadOnly(String name) {
    return '$name (synkronisert, skrivebeskyttet)';
  }

  @override
  String get addContactPickPhonebook =>
      'Vennligst velg telefonboken som kontakten skal legges inn i.';

  @override
  String get addContactNotWritable =>
      'Denne telefonboken er synkronisert og skrivebeskyttet. Vennligst velg en annen.';

  @override
  String get addContactPhonebookMoved =>
      'Den lagrede telefonboken finnes ikke lenger. Vennligst velg på nytt.';

  @override
  String get addContactNoWritablePhonebook =>
      'Fritz!Box har ingen telefonbok der man kan legge inn kontakter.';

  @override
  String get addContactPhonebooksUnreadable =>
      'Telefonbøkene til Fritz!Box kunne ikke leses. Prøv igjen senere.';

  @override
  String addContactError(String error) {
    return 'Kunne ikke opprette kontakt: $error';
  }

  @override
  String contactAdded(String name) {
    return '$name er lagt til i telefonboken til Fritz!Box.';
  }

  @override
  String get fritzboxNotReachableForContact =>
      'Fritz!Box er ikke tilgjengelig. Kontakter for Fritz!Box-samtaler kan kun opprettes i hjemmenettverket.';

  @override
  String get noContactsApp =>
      'Det ble ikke funnet noen kontakt-app som kan brukes til å opprette kontakten.';
}
