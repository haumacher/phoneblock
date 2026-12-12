// ignore: unused_import
import 'package:intl/intl.dart' as intl;
import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for Swedish (`sv`).
class AppLocalizationsSv extends AppLocalizations {
  AppLocalizationsSv([String locale = 'sv']) : super(locale);

  @override
  String get mailboxForwardingTitle => 'Postlåda vid blockerade samtal';

  @override
  String get mailboxForwardingSubtitle =>
      'Kontrollera eller ändra vidarekoppling vid upptaget';

  @override
  String get mailboxForwardingExplanation =>
      'PhoneBlock avvisar samtal från blockerade nummer. Ditt mobilnätverk signalerar då upptaget till den som ringer och vidarebefordrar eventuellt samtalet till din röstbrevlåda.';

  @override
  String get mailboxForwardingTradeoff =>
      'Om du endast inaktiverar vidarekoppling vid upptaget förblir vidarekopplingarna vid icke-mottagande och otillgänglighet oförändrade. Även uppringare vars samtal du själv avvisar hör då upptaget och når inte röstbrevlådan.';

  @override
  String get mailboxForwardingReminder =>
      'Kontrollera statusen innan du inaktiverar vidarebefordringen och anteckna det visade postlådenumret. Du kan spara det nedan för att senare återaktivera funktionen. Knapparna öppnar telefonappen med rätt kod; tryck där på Ring.';

  @override
  String get mailboxCheckStatus => 'Kontrollera status';

  @override
  String get mailboxDisableBusy => 'Inaktivera vid upptagen';

  @override
  String get mailboxEnableBusy => 'Aktivera igen (återgå)';

  @override
  String get mailboxFallbackTitle =>
      'Om vidarebefordringen inte går att återaktivera';

  @override
  String get mailboxNumberHint => 'Postlådenummer från ”Kontrollera status”';

  @override
  String get mailboxNumberInvalid =>
      'Ange endast siffror och eventuellt ett inledande +.';

  @override
  String get mailboxEnableWithNumber => 'Aktivera med röstbrevlådanummer';

  @override
  String get mailboxCarrierHint =>
      'Koderna fungerar i de flesta GSM- och LTE-nät. Vissa operatörer använder andra koder. Fråga vid behov din operatör.';

  @override
  String get mailboxSmsHint =>
      'Många operatörer erbjuder dessutom möjligheten att inaktivera SMS om missade samtal utan meddelande i röstbrevlådans inställningar.';

  @override
  String get mailboxFaq => 'Mer information på PhoneBlock';

  @override
  String get mailboxDialerError => 'Telefonappen kunde inte öppnas.';

  @override
  String get mailboxLinkError => 'Webbsidan kunde inte öppnas.';

  @override
  String get mailboxStorageError =>
      'Det gick inte att spara eller ladda postlådanumret.';

  @override
  String get appTitle => 'TelefonBlock Mobil';

  @override
  String get settings => 'Inställningar';

  @override
  String get deleteAll => 'Radera alla';

  @override
  String get noCallsYet => 'Inga samtal filtrerade ännu';

  @override
  String get noCallsDescription =>
      'PhoneBlock screenar automatiskt inkommande samtal och blockerar SPAM-samtal.';

  @override
  String get blocked => 'Blockerad';

  @override
  String get accepted => 'Accepterad';

  @override
  String get notBlocked => 'Inte blockerad';

  @override
  String get missed => 'Missad';

  @override
  String votes(int count) {
    return '$count röster';
  }

  @override
  String get viewOnPhoneBlock => 'Visa på PhoneBlock';

  @override
  String get confirmDeleteAll => 'Radera alla filtrerade samtal?';

  @override
  String get confirmDeleteAllMessage => 'Denna åtgärd kan inte ångras.';

  @override
  String get cancel => 'Avbryt';

  @override
  String get delete => 'Radera';

  @override
  String get settingsTitle => 'Inställningar';

  @override
  String get callScreening => 'Filtrering av samtal';

  @override
  String get minSpamReports => 'Minimalt med SPAM-meddelanden';

  @override
  String minSpamReportsDescription(int count) {
    return 'Numren är blockerade från och med $count meddelanden';
  }

  @override
  String get blockNumberRanges => 'Blocknummerintervall';

  @override
  String get blockNumberRangesDescription =>
      'Blockera områden med många SPAM-meddelanden';

  @override
  String get minSpamReportsInRange =>
      'Minimalt antal SPAM-meddelanden i området';

  @override
  String minSpamReportsInRangeDescription(int count) {
    return 'Områden blockeras från $count meddelanden och framåt';
  }

  @override
  String get about => 'Om';

  @override
  String get version => 'Version';

  @override
  String get developer => 'Utvecklare';

  @override
  String get developerName => 'Bernhard Haumacher';

  @override
  String get diagnosticLog => 'Diagnostiskt protokoll';

  @override
  String get diagnosticLogShare => 'Aktie';

  @override
  String get diagnosticLogClear => 'Radera';

  @override
  String get diagnosticLogRefresh => 'Uppdatera';

  @override
  String get diagnosticLogEmpty => 'Loggen är tom.';

  @override
  String get diagnosticLogReadError =>
      '(Loggfilen är för närvarande inte läsbar)';

  @override
  String get diagnosticLogClearConfirmTitle => 'Radera logg?';

  @override
  String get diagnosticLogClearConfirmBody =>
      'Alla poster i diagnosloggen tas bort.';

  @override
  String get diagnosticLogShareSubject =>
      'Diagnostiskt protokoll för PhoneBlock';

  @override
  String get website => 'Webbplats';

  @override
  String get websiteUrl => 'phoneblock.net';

  @override
  String get sourceCode => 'Källkod';

  @override
  String get sourceCodeLicense => 'Öppen källkod (GPL-3.0)';

  @override
  String get reportProblem => 'Rapportera ett problem';

  @override
  String get reportProblemSubtitle => 'GitHub-problem';

  @override
  String get aboutDescription =>
      'PhoneBlock är ett öppen källkodsprojekt utan spårning och utan reklam. Tjänsten finansieras genom donationer.';

  @override
  String get donate => 'Donationer';

  @override
  String pendingCallsNotification(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count nya filtrerade samtal',
      one: '1 nytt filtrerat samtal',
    );
    return '$_temp0';
  }

  @override
  String get tapToOpen => 'Tryck för att öppna appen';

  @override
  String get setupWelcome => 'Välkommen till PhoneBlock Mobile';

  @override
  String get setupPermissionsRequired => 'Erforderliga tillstånd';

  @override
  String get grantPermission => 'Beviljande av tillstånd';

  @override
  String get continue_ => 'Ytterligare';

  @override
  String get finish => 'Redo';

  @override
  String get loginRequired => 'Registrering av PhoneBlock';

  @override
  String get loginToPhoneBlock => 'Registrera dig med PhoneBlock';

  @override
  String get verifyingLogin => 'Registreringen kommer att kontrolleras...';

  @override
  String get loginFailed => 'Inloggning misslyckades';

  @override
  String get loginSuccess => 'Registrering framgångsrik!';

  @override
  String get reportAsLegitimate => 'Rapportera som legitimt';

  @override
  String get reportAsSpam => 'Rapportera som SPAM';

  @override
  String get viewOnPhoneBlockMenu => 'Visa på PhoneBlock';

  @override
  String get copyNumber => 'Kopia nummer';

  @override
  String get numberCopied => 'Nummer kopierat till urklipp';

  @override
  String get deleteCall => 'Radera';

  @override
  String get report => 'Rapport';

  @override
  String get notLoggedIn => 'Inte registrerad. Vänligen logga in.';

  @override
  String reportedAsLegitimate(String phoneNumber) {
    return '$phoneNumber rapporteras som legitimt';
  }

  @override
  String reportError(String error) {
    return 'Fel vid rapportering: $error';
  }

  @override
  String get numberRejectedByServer =>
      'Numret accepterades inte av servern. Kontrollera formatet.';

  @override
  String reportedAsSpam(String phoneNumber) {
    return '$phoneNumber rapporterat som SPAM';
  }

  @override
  String get selectSpamCategory => 'Välj SPAM-kategori';

  @override
  String get errorDeletingAllCalls => 'Fel vid borttagning av alla samtal';

  @override
  String get errorDeletingCall => 'Fel vid avbrytande av samtal';

  @override
  String get notLoggedInShort => 'Ej registrerad';

  @override
  String get errorOpeningPhoneBlock => 'Fel vid öppning av PhoneBlock.';

  @override
  String get permissionNotGranted => 'Tillstånd har inte beviljats.';

  @override
  String get setupTitle => 'PhoneBlock Mobile - Inställning';

  @override
  String get welcome => 'Välkommen till';

  @override
  String get connectPhoneBlockAccount => 'Anslut PhoneBlock-konto';

  @override
  String get permissions => 'Behörigheter';

  @override
  String get allowCallFiltering => 'Tillåt att samtal filtreras';

  @override
  String get done => 'Redo';

  @override
  String get setupComplete => 'Installationen slutförd';

  @override
  String get minReportsCount => 'Minsta antal meddelanden';

  @override
  String callsBlockedAfterReports(int count) {
    return 'Samtal blockeras från $count meddelanden';
  }

  @override
  String rangesBlockedAfterReports(int count) {
    return 'Områden blockeras från $count meddelanden och framåt';
  }

  @override
  String get welcomeMessage =>
      'Välkommen till PhoneBlock Mobile!\n\nDen här appen hjälper dig att blockera spam-samtal automatiskt. Du behöver ett gratis konto hos PhoneBlock.net.\n\nAnslut ditt PhoneBlock-konto för att fortsätta:';

  @override
  String get connectToPhoneBlock => 'Anslut med PhoneBlock';

  @override
  String get connectedToPhoneBlock => 'Ansluten med PhoneBlock';

  @override
  String get accountConnectedSuccessfully => '✓ Konto framgångsrikt anslutet';

  @override
  String get permissionsMessage =>
      'För att automatiskt blockera spam-samtal kräver PhoneBlock Mobile behörighet att kontrollera inkommande samtal.\n\nDenna behörighet krävs för att appen ska fungera:';

  @override
  String get permissionGranted => 'Beviljat tillstånd';

  @override
  String get permissionGrantedSuccessfully =>
      '✓ Godkännande framgångsrikt beviljat';

  @override
  String get setupCompleteMessage =>
      'Installationen är klar!\n\nPhoneBlock Mobile är nu redo att blockera spam-samtal. Appen screenar automatiskt inkommande samtal och blockerar kända spamnummer baserat på PhoneBlocks databas.\n\nTryck på \"Done\" för att gå till huvudvyn.';

  @override
  String get verifyingLoginTitle => 'Kontrollera inloggning';

  @override
  String get loginSuccessMessage => 'Inloggningen lyckades!';

  @override
  String get redirectingToSetup => 'Vidarebefordran till anläggningen...';

  @override
  String tokenVerificationFailed(String error) {
    return 'Tokenverifiering misslyckades: $error';
  }

  @override
  String get backToSetup => 'Tillbaka till anläggningen';

  @override
  String get tokenBeingVerified => 'Token är kontrollerad...';

  @override
  String get failedToOpenPhoneBlock => 'PhoneBlock kunde inte öppnas.';

  @override
  String get ratingLegitimate => 'Legitim';

  @override
  String get ratingAdvertising => 'Annonsering';

  @override
  String get ratingSpam => 'SPAM';

  @override
  String get ratingPingCall => 'Ping-samtal';

  @override
  String get ratingGamble => 'Konkurrens';

  @override
  String get ratingFraud => 'Bedrägeri';

  @override
  String get ratingPoll => 'Undersökning';

  @override
  String get noLoginTokenReceived => 'Ingen inloggningstoken mottagen.';

  @override
  String get settingSaved => 'Inställning sparad';

  @override
  String get errorSaving => 'Fel när du sparar';

  @override
  String ratePhoneNumber(String phoneNumber) {
    return 'Pris $phoneNumber';
  }

  @override
  String reportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count klagomål',
      one: '1 Klagomål',
    );
    return '$_temp0';
  }

  @override
  String rangeReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Klagomål i nummerintervallet',
      one: '1 Klagomål i nummerintervallet',
    );
    return '$_temp0';
  }

  @override
  String legitimateReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Legitima meddelanden',
      one: '1 Legitimt meddelande',
    );
    return '$_temp0';
  }

  @override
  String get noReports => 'Inga meddelanden';

  @override
  String todayTime(String time) {
    return 'Idag, $time';
  }

  @override
  String yesterdayTime(String time) {
    return 'Igår, $time';
  }

  @override
  String get callHistoryRetention => 'Lagring av samtalshistorik';

  @override
  String retentionPeriodDescription(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: 'Behåll samtal $days dagar',
      one: 'Behåll samtal 1 dag',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfinite => 'Behåll alla samtal';

  @override
  String retentionDays(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: '$days dagar',
      one: '1 dag',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfiniteOption => 'Obegränsad';

  @override
  String get addCommentSpam => 'Lägg till kommentar (valfritt)';

  @override
  String get commentHintSpam =>
      'Varför är det här skräppost? Vad handlade samtalet om? Var vänlig och var artig.';

  @override
  String get addCommentLegitimate => 'Lägg till kommentar (valfritt)';

  @override
  String get commentHintLegitimate =>
      'Varför är det här legitimt? Vem ringde dig? Var vänlig och var artig.';

  @override
  String get serverSettings => 'Serverinställningar';

  @override
  String get serverSettingsDescription =>
      'Hantera inställningarna för ditt PhoneBlock-konto';

  @override
  String get searchNumber => 'Sök nummer';

  @override
  String get searchPhoneNumber => 'Sök telefonnummer';

  @override
  String get enterPhoneNumber => 'Ange telefonnummer';

  @override
  String get phoneNumberHint => 't.ex. +49 123 456789';

  @override
  String get search => 'Sök';

  @override
  String get invalidPhoneNumber => 'Vänligen ange ett giltigt telefonnummer';

  @override
  String get blacklistTitle => 'Svarta listan';

  @override
  String get blacklistDescription => 'Nummer som blockerats av dig';

  @override
  String get whitelistTitle => 'Vitlista';

  @override
  String get whitelistDescription => 'Nummer som du har markerat som legitima';

  @override
  String get blacklistEmpty => 'Din svarta lista är tom';

  @override
  String get whitelistEmpty => 'Din vitlista är tom';

  @override
  String get blacklistEmptyHelp =>
      'Lägg till nummer genom att rapportera oönskade samtal som skräppost.';

  @override
  String get whitelistEmptyHelp =>
      'Lägg till nummer genom att rapportera blockerade samtal som legitima.';

  @override
  String get errorLoadingList => 'Fel vid laddning av listan';

  @override
  String get numberRemovedFromList => 'Antal borttagna';

  @override
  String get errorRemovingNumber => 'Fel när du tar bort numret';

  @override
  String get confirmRemoval => 'Bekräfta borttagning';

  @override
  String confirmRemoveFromBlacklist(Object phone) {
    return 'Ta bort $phone från den svarta listan?';
  }

  @override
  String confirmRemoveFromWhitelist(Object phone) {
    return 'Ta bort $phone från vitlistan?';
  }

  @override
  String get remove => 'Ta bort';

  @override
  String get retry => 'Försök igen';

  @override
  String get editComment => 'Redigera kommentar';

  @override
  String get commentLabel => 'Kommentar';

  @override
  String get commentHint => 'Lägg till en anteckning till detta nummer';

  @override
  String get save => 'Spara';

  @override
  String get commentUpdated => 'Kommentar uppdaterad';

  @override
  String get errorUpdatingComment => 'Fel vid uppdatering av kommentaren';

  @override
  String get notificationsTitle => 'Meddelanden';

  @override
  String get notificationsDescription =>
      'Visa meddelanden om filtrerade samtal';

  @override
  String get appearance => 'Utseende';

  @override
  String get themeMode => 'Design';

  @override
  String get themeModeDescription => 'Välj en ljus eller mörk design';

  @override
  String get themeModeSystem => 'Systemstandard';

  @override
  String get themeModeLight => 'Ljus';

  @override
  String get themeModeDark => 'Mörk';

  @override
  String get experimentalFeatures => 'Experimentella funktioner';

  @override
  String get answerbotFeature => 'Telefonsvarare (Answerbot)';

  @override
  String get answerbotFeatureDescription =>
      'Experiment: Hantera SPAM-svarare för Fritz!Box i appen';

  @override
  String get answerbotMenuTitle => 'Telefonsvarare';

  @override
  String get answerbotMenuDescription => 'Hantera telefonsvarare för SPAM';

  @override
  String potentialSpamLabel(String rating) {
    return 'Misstänkt: $rating';
  }

  @override
  String get statistics => 'Statistik';

  @override
  String get blockedCallsCount => 'Blockerade samtal';

  @override
  String get suspiciousCallsCount => 'Misstänkta samtal';

  @override
  String get fritzboxTitle => 'Fritz!Box';

  @override
  String get fritzboxConnected => 'Ansluten och skyddad';

  @override
  String get fritzboxConnectedPlain => 'Ansluten';

  @override
  String get fritzboxOffline => 'Ej tillgänglig';

  @override
  String get fritzboxError => 'Fel i anslutningen';

  @override
  String get fritzboxNotConfiguredShort => 'Inte konfigurerad';

  @override
  String get fritzboxNotConfigured => 'Ingen Fritz!Box installerad';

  @override
  String get fritzboxNotConfiguredDescription =>
      'Anslut din Fritz!Box för att ta emot samtal från din fasta telefon.';

  @override
  String get fritzboxConnect => 'Anslut Fritz!Box';

  @override
  String get fritzboxDisconnect => 'Koppla bort Fritz!Box';

  @override
  String get fritzboxDisconnectTitle => 'Koppla bort Fritz! boxen?';

  @override
  String get fritzboxDisconnectMessage =>
      'De sparade samtalen och åtkomstdata raderas.';

  @override
  String get fritzboxSyncNow => 'Synkronisera nu';

  @override
  String get fritzboxSyncDescription => 'Hämtar samtalslistan från Fritz!';

  @override
  String get fritzboxLogKnownCallers => 'Logga kända uppringare';

  @override
  String get fritzboxLogKnownCallersDescription =>
      'Visa även samtal från nummer i Fritz!Box-telefonboken i samtalslistan';

  @override
  String get fritzboxCallFilter => 'Filtrera samtalslistan';

  @override
  String get fritzboxCallFilterAll => 'Alla samtal';

  @override
  String get fritzboxCallFilterTo => 'Samtal till';

  @override
  String get fritzboxCallFilterBy => 'Mottagen av';

  @override
  String get fritzboxCallFilterMobile => 'Mobiltelefon';

  @override
  String get fritzboxCallFilterMissed => 'Missade';

  @override
  String get fritzboxCallFilterHint =>
      'Om inget är markerat i en grupp visas alla samtal.';

  @override
  String get fritzboxCallFilterGone => 'Finns inte längre i Fritz!Box';

  @override
  String get fritzboxCallFilterRefused =>
      'Fritz!Box har avvisat förfrågan om telefonnummer och enheter.';

  @override
  String get fritzboxCallFilterFailed =>
      'Det gick inte att hämta telefonnummer och enheter från Fritz!Box.';

  @override
  String get fritzboxCallFilterFallback =>
      'De poster som visas här kommer från tidigare samtal.';

  @override
  String get callListFiltered => 'Filtrerad';

  @override
  String get callListChangeFilter => 'Ändra filter';

  @override
  String get callListNoMatchingCalls => 'Inga samtal för detta filter.';

  @override
  String fritzboxSyncComplete(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count nya samtal synkroniserade',
      one: '1 nytt samtal synkroniserat',
      zero: 'Inga nya samtal',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxSyncError => 'Fel under synkronisering';

  @override
  String get fritzboxVersion => 'FRITZ!OS version';

  @override
  String get fritzboxHost => 'Adress';

  @override
  String get fritzboxCachedCalls => 'Sparade samtal';

  @override
  String get fritzboxLastSync => 'Senaste synkronisering';

  @override
  String get fritzboxJustNow => 'Just nu';

  @override
  String fritzboxMinutesAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Före $count minuter',
      one: '1 minut sedan',
    );
    return '$_temp0';
  }

  @override
  String fritzboxHoursAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count timmar sedan',
      one: '1 timme sedan',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxWizardTitle => 'Anslut Fritz!Box';

  @override
  String get fritzboxStepDetection => 'Hitta Fritz!Box';

  @override
  String get fritzboxStepDetectionSubtitle => 'Automatisk sökning i nätverket';

  @override
  String get fritzboxStepLogin => 'Logga in';

  @override
  String get fritzboxStepLoginSubtitle => 'Ange åtkomstdata';

  @override
  String get fritzboxSearching => 'Sök efter Fritz!Box...';

  @override
  String get fritzboxNotFound => 'Fritz!Box hittades inte';

  @override
  String get fritzboxNotFoundDescription =>
      'Fritz!Box kunde inte hittas automatiskt. Vänligen ange adressen manuellt.';

  @override
  String get fritzboxHostLabel => 'Fritz!Boxadress';

  @override
  String get fritzboxRetrySearch => 'Sök igen';

  @override
  String get fritzboxManualConnect => 'Anslut';

  @override
  String get fritzboxEnterAddressManually => 'Ange adressen manuellt';

  @override
  String get fritzboxInvalidAddress =>
      'Ogiltig adress. Ange en IP-adress eller ett värdnamn.';

  @override
  String get fritzboxChooseDevice =>
      'Flera enheter har hittats. Välj din Fritz!Box.';

  @override
  String get localNetworkRationale =>
      'För att kunna hitta Fritz!Box och kommunicera med den behöver PhoneBlock åtkomst till ditt hemnätverk.';

  @override
  String get localNetworkAllow => 'Tillåt åtkomst';

  @override
  String get localNetworkDenied => 'Åtkomst till hemnätverket tillåts inte';

  @override
  String get localNetworkOpenSettings => 'Öppna inställningar';

  @override
  String get fritzboxLoginDescription =>
      'Ange dina Fritz!Box-åtkomstuppgifter. Du hittar dem i Fritz!Box användargränssnitt under System > Fritz!Box-användare.';

  @override
  String get fritzboxShowUsername => 'Ange användarnamn';

  @override
  String get fritzboxShowUsernameHint => 'Standardanvändaren används normalt';

  @override
  String get fritzboxUsernameLabel => 'Användarens namn';

  @override
  String get fritzboxPasswordLabel => 'Lösenord';

  @override
  String get fritzboxCredentialsNote =>
      'Dina åtkomstuppgifter lagras på ett säkert sätt på din enhet.';

  @override
  String get fritzboxTestAndSave => 'Testning och sparande';

  @override
  String get fritzboxConnectionFailed =>
      'Anslutningen misslyckades. Vänligen kontrollera åtkomstdata.';

  @override
  String get fritzboxFillAllFields => 'Vänligen fyll i alla fält.';

  @override
  String get fritzboxOfflineBanner =>
      'Fritz! box ej nåbar - visa sparade samtal';

  @override
  String get sourceMobile => 'Mobil';

  @override
  String get sourceFritzbox => 'Fritz!Box';

  @override
  String get fritzboxStepBlocklist => 'Skydd mot skräppost';

  @override
  String get fritzboxStepBlocklistSubtitle => 'Upprätta blocklista';

  @override
  String get fritzboxBlocklistDescription =>
      'Välj hur din Fritz!Box ska skyddas mot spam-samtal.';

  @override
  String get fritzboxCardDavTitle => 'CardDAV blocklista';

  @override
  String get fritzboxCardDavDescription =>
      'Fritz!Box synkroniserar blockeringslistan direkt med PhoneBlock. Rekommenderas för FRITZ!OS 7.20+.';

  @override
  String get fritzboxSkipBlocklist => 'Ställ in senare';

  @override
  String get fritzboxSkipBlocklistDescription =>
      'Du kan aktivera skräppostskyddet senare i inställningarna.';

  @override
  String get fritzboxVersionTooOldForCardDav =>
      'CardDAV kräver FRITZ!OS 7.20 eller nyare. Din Fritz!Box har en äldre version.';

  @override
  String get fritzboxFinishSetup => 'Slutföra installationen';

  @override
  String get fritzboxPhoneBlockNotLoggedIn =>
      'Vänligen logga in på PhoneBlock först.';

  @override
  String get fritzboxCannotGetUsername =>
      'PhoneBlock-användarnamnet kunde inte hämtas.';

  @override
  String get fritzboxBlocklistConfigFailed =>
      'Blocklistan kunde inte sättas upp.';

  @override
  String get fritzboxNeedsSettingsRight =>
      'För detta behöver Fritz!Box-användaren behörigheten ”FRITZ!Box-inställningar”.';

  @override
  String get fritzboxCardDavStatus => 'CardDAV-status';

  @override
  String get fritzboxCardDavStatusSynced => 'Synkroniserad';

  @override
  String get fritzboxCardDavStatusPending => 'Synkronisering pågår';

  @override
  String get fritzboxCardDavStatusError => 'Synkroniseringsfel';

  @override
  String get fritzboxCardDavStatusDisabled => 'Avaktiverad';

  @override
  String get fritzboxCardDavNote =>
      'Fritz!Box synkroniserar telefonboken en gång om dagen vid midnatt.';

  @override
  String get fritzboxBlocklistMode => 'Läge för skydd mot skräppost';

  @override
  String get fritzboxBlocklistModeCardDav =>
      'CardDAV (automatisk synkronisering)';

  @override
  String get fritzboxBlocklistModeNone => 'Ej aktiverad';

  @override
  String get fritzboxEnableCardDav => 'Aktivera CardDAV';

  @override
  String get fritzboxEnableCardDavDescription =>
      'Synkronisera blockeringslistan för skräppost direkt med Fritz!Box';

  @override
  String get fritzboxCardDavEnabled => 'CardDAV blocklista aktiverad';

  @override
  String get fritzboxDisableCardDav => 'Ta bort blocklista';

  @override
  String get fritzboxDisableCardDavTitle => 'Ta bort blocklista?';

  @override
  String get fritzboxDisableCardDavMessage =>
      'Blocklistan tas bort från Fritz!';

  @override
  String get fritzboxDisable => 'Ta bort';

  @override
  String get fritzboxCardDavDisabled => 'Blocklista borttagen';

  @override
  String get fritzboxAnswerbotTitle => 'Telefonsvarare';

  @override
  String get fritzboxAnswerbotActive => 'Telefonsvarare aktiv';

  @override
  String get fritzboxAnswerbotPaused => 'Telefonsvararen pausad';

  @override
  String get fritzboxAnswerbotNotRegistered =>
      'Telefonsvararen är inte ansluten';

  @override
  String get fritzboxAnswerbotEnabling => 'Aktivera telefonsvararen...';

  @override
  String get fritzboxAnswerbotDescription =>
      'SPAM-samtal besvaras automatiskt av PhoneBlocks telefonsvarare.';

  @override
  String get fritzboxEnableAnswerbot => 'Aktivera telefonsvarare';

  @override
  String get fritzboxEnableAnswerbotDescription =>
      'Få SPAM-samtal automatiskt besvarade av PhoneBlocks telefonsvarare';

  @override
  String get fritzboxDisableAnswerbot => 'Ta bort telefonsvararen';

  @override
  String get fritzboxDisableAnswerbotTitle => 'Ta bort telefonsvararen?';

  @override
  String get fritzboxDisableAnswerbotMessage =>
      'Telefonsvararen PhoneBlock tas bort från Fritz!Box och avaktiveras på servern.';

  @override
  String get fritzboxAnswerbotEnabled => 'Telefonsvarare aktiverad';

  @override
  String get fritzboxAnswerbotDisabled => 'Telefonsvarare avaktiverad';

  @override
  String get fritzboxAnswerbotSetupFailed =>
      'Telefonsvararen kunde inte ställas in.';

  @override
  String get fritzboxAnswerbotStepCreating => 'Skapa en telefonsvarare...';

  @override
  String get fritzboxAnswerbotStepDetecting => 'Kontrollera extern åtkomst...';

  @override
  String get fritzboxAnswerbotStepDynDns => 'Konfigurera DynDNS ...';

  @override
  String get fritzboxAnswerbotStepWaitingDynDns =>
      'Väntar på DynDNS-registrering...';

  @override
  String get fritzboxAnswerbotStepSip => 'Registrera SIP-enhet...';

  @override
  String get fritzboxAnswerbotStepInternetAccess =>
      'Aktivera internetåtkomst...';

  @override
  String get fritzboxAnswerbotStepEnabling => 'Aktivera telefonsvararen...';

  @override
  String get fritzboxAnswerbotStepWaiting => 'Väntar på registrering...';

  @override
  String get fritzboxAnswerbotSetupTitle => 'Konfigurera en telefonsvarare';

  @override
  String get fritzboxAnswerbotSetupSuccess =>
      'Telefonsvararen har konfigurerats framgångsrikt och är nu aktiv.';

  @override
  String fritzboxAnswerbotSetupErrorDetail(String error) {
    return 'Fel: $error';
  }

  @override
  String get fritzboxAnswerbotStepSecondFactor =>
      'Vänligen bekräfta åtkomst på din Fritz!Box...';

  @override
  String get fritzboxSecondFactorButton => 'Tryck på valfri knapp på Fritz!Box';

  @override
  String fritzboxSecondFactorDtmf(String code) {
    return 'Eller slå $code på en ansluten telefon';
  }

  @override
  String get fritzboxAnswerbotSettings => 'Inställningar för Answerbot';

  @override
  String get wildcardRulesHeader => 'Regler för jokertecken';

  @override
  String get blockedNumbersHeader => 'Blockerade nummer';

  @override
  String get addNumber => 'Lägg till nummer';

  @override
  String get phoneNumberLabel => 'Telefonnummer';

  @override
  String get wildcardToggle => 'Blocknummerintervall';

  @override
  String get wildcardOnlyBlacklist =>
      'Jokertecken (*) är endast tillåtna i blockeringslistan.';

  @override
  String get wildcardHint => 'Spärrar alla nummer som börjar med detta prefix';

  @override
  String get wildcardTooShort =>
      'Prefixet måste innehålla minst en landskod (t.ex. +43)';

  @override
  String get wildcardInvalidFormat =>
      'Ogiltigt nummerformat. Vänligen använd en internationell uppringningskod (t.ex. +43 eller 0043).';

  @override
  String get wildcardDuplicate => 'Den här nummerserien är redan blockerad.';

  @override
  String get wildcardAdded => 'Nummerintervall blockerat';

  @override
  String get wildcardRemoved => 'Wildcard-regel borttagen';

  @override
  String get wildcardAddFailed =>
      'Det gick inte att spärra nummerintervallet: PhoneBlock är inte tillgängligt. Försök igen senare.';

  @override
  String get wildcardRemoveFailed =>
      'Jokerteckneregeln kunde inte tas bort: PhoneBlock är inte tillgängligt. Försök igen senare.';

  @override
  String confirmRemoveWildcard(String prefix) {
    return 'Ta verkligen bort jokerteckenregel $prefix *?';
  }

  @override
  String get numberAdded => 'Nummer läggs till på svart lista';

  @override
  String get addCommentWildcard => 'Lägg till kommentar (valfritt)';

  @override
  String get commentHintWildcard => 'Varför blockerar du den här nummerserien?';

  @override
  String get next => 'Ytterligare';

  @override
  String get add => 'Lägg till';

  @override
  String get onPersonalBlocklist => 'På din blocklista';

  @override
  String get wildcardBlocked => 'Jokerteckenregel';

  @override
  String matchedWildcardFilter(String prefix) {
    return 'Filter: $prefix';
  }

  @override
  String get blocklistCache => 'Blocklist cache';

  @override
  String blocklistCachedEntries(int count) {
    return '$count antal';
  }

  @override
  String blocklistLastSync(String time) {
    return 'Senaste synkronisering';
  }

  @override
  String get blocklistLastSyncNever => 'Aldrig';

  @override
  String blocklistLastSyncAgoDays(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Dagar',
      one: 'Dag',
    );
    return 'före $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoHours(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Timmar',
      one: 'Timme',
    );
    return 'före $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoMinutes(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Protokoll',
      one: 'Minut',
    );
    return 'före $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoSeconds(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Sekunder',
      one: 'Andra',
    );
    return 'före $count $_temp0';
  }

  @override
  String get blocklistVersion => 'Version';

  @override
  String get blocklistSyncNow => 'Synkronisera nu';

  @override
  String get blocklistSyncing => 'Synkronisera...';

  @override
  String get blocklistSyncSuccess => 'Synkroniseringen av blocklistan lyckades';

  @override
  String get blocklistSyncFailed =>
      'Synkroniseringen av blocklistan misslyckades';

  @override
  String personalizedAddedDate(String date) {
    return 'Tillagd: $date';
  }

  @override
  String get countryFilterTitle => 'Blockera samtal från utlandet';

  @override
  String get countryFilterDescription =>
      'Endast samtal från de tillåtna länderna släpps igenom.';

  @override
  String get countryFilterOff => 'Av';

  @override
  String get allowedCountries => 'Tillåtna länder';

  @override
  String get addCountry => 'Lägg till land';

  @override
  String get searchCountry => 'Sök land eller riktnummer';

  @override
  String countrySharedCallingCode(String countries) {
    return 'Gäller även för $countries';
  }

  @override
  String get countryFilterKeepOne => 'Minst ett land måste förbli tillåtet.';

  @override
  String get countryFilterBlocked => 'Landsfilter';

  @override
  String get blockHiddenNumbers => 'Blockera samtal med dold nummer';

  @override
  String get blockHiddenNumbersDescription =>
      'Samtal utan angivet nummer avvisas.';

  @override
  String get hiddenNumber => 'Dolt nummer';

  @override
  String get hiddenNumberBlocked => 'Anonym';

  @override
  String get addContact => 'Skapa kontakt';

  @override
  String get addContactTitle => 'Skapa kontakt i Fritz!Box';

  @override
  String get addContactName => 'Namn';

  @override
  String get addContactNameRequired => 'Ange ett namn.';

  @override
  String get addContactNumberType => 'Typ av nummer';

  @override
  String get numberTypeHome => 'Privat';

  @override
  String get numberTypeMobile => 'Mobil';

  @override
  String get numberTypeWork => 'Företag';

  @override
  String get numberTypeFaxHome => 'Privat fax';

  @override
  String get numberTypeFaxWork => 'Fax för företag';

  @override
  String get addContactVip => 'Viktig person (VIP)';

  @override
  String get addContactPhonebook => 'Telefonbok';

  @override
  String get addContactChangePhonebook => 'Ändra';

  @override
  String phonebookReadOnly(String name) {
    return '$name (synkroniserad, skrivskyddad)';
  }

  @override
  String get addContactPickPhonebook =>
      'Välj den telefonbok där kontakten ska läggas in.';

  @override
  String get addContactNotWritable =>
      'Denna telefonbok är synkroniserad och skrivskyddad. Välj en annan.';

  @override
  String get addContactPhonebookMoved =>
      'Den sparade telefonboken finns inte längre. Vänligen välj på nytt.';

  @override
  String get addContactNoWritablePhonebook =>
      'Fritz!Box har ingen telefonbok där kontakter kan läggas in.';

  @override
  String get addContactPhonebooksUnreadable =>
      'Telefonböckerna i Fritz!Box kunde inte läsas. Försök igen senare.';

  @override
  String addContactError(String error) {
    return 'Det gick inte att skapa kontakten: $error';
  }

  @override
  String contactAdded(String name) {
    return '$name har lagts till i Fritz!Box-telefonboken.';
  }

  @override
  String get fritzboxNotReachableForContact =>
      'Fritz!Box kan inte nås. Kontakter för Fritz!Box-samtal kan endast skapas i hemnätverket.';

  @override
  String get noContactsApp =>
      'Ingen kontaktapp hittades som kan användas för att skapa kontakten.';
}
