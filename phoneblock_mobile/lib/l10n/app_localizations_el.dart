// ignore: unused_import
import 'package:intl/intl.dart' as intl;
import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for Modern Greek (`el`).
class AppLocalizationsEl extends AppLocalizations {
  AppLocalizationsEl([String locale = 'el']) : super(locale);

  @override
  String get mailboxForwardingTitle =>
      'Θυρίδα αλληλογραφίας σε περίπτωση αποκλεισμένων κλήσεων';

  @override
  String get mailboxForwardingSubtitle =>
      'Έλεγχος ή αλλαγή της προώθησης κλήσεων όταν η γραμμή είναι κατειλημμένη';

  @override
  String get mailboxForwardingExplanation =>
      'Το PhoneBlock απορρίπτει τις κλήσεις από αποκλεισμένους αριθμούς. Το δίκτυο κινητής τηλεφωνίας σας εμφανίζει τότε στον καλούντα ότι η γραμμή είναι κατειλημμένη και ενδέχεται να προωθήσει την κλήση στον τηλεφωνητή σας.';

  @override
  String get mailboxForwardingTradeoff =>
      'Εάν απενεργοποιήσετε μόνο την προώθηση κλήσεων όταν η γραμμή είναι κατειλημμένη, οι ρυθμίσεις προώθησης κλήσεων σε περίπτωση μη απάντησης και μη διαθεσιμότητας παραμένουν αμετάβλητες. Ακόμη και οι καλούντες των οποίων την κλήση απορρίπτετε εσείς οι ίδιοι θα ακούνε τον ήχο «κατειλημμένης γραμμής» και δεν θα μπορούν να φτάσουν στον τηλεφωνητή.';

  @override
  String get mailboxForwardingReminder =>
      'Πριν απενεργοποιήσετε τη λειτουργία, ελέγξτε την κατάσταση και σημειώστε τον αριθμό του γραμματοκιβωτίου που εμφανίζεται. Μπορείτε να τον αποθηκεύσετε παρακάτω για να τον χρησιμοποιήσετε αργότερα, όταν θα θέλετε να ενεργοποιήσετε ξανά τη λειτουργία. Τα κουμπιά ανοίγουν την εφαρμογή τηλεφώνου με τον αντίστοιχο κωδικό· πατήστε εκεί το κουμπί «Κλήση».';

  @override
  String get mailboxCheckStatus => 'Έλεγχος κατάστασης';

  @override
  String get mailboxDisableBusy =>
      'Απενεργοποίηση του γραμματοκιβωτίου όταν η γραμμή είναι κατειλημμένη';

  @override
  String get mailboxEnableBusy => 'Επανενεργοποίηση (αναίρεση)';

  @override
  String get mailboxFallbackTitle =>
      'Σε περίπτωση που δεν είναι δυνατή η επανενεργοποίηση της προώθησης';

  @override
  String get mailboxNumberHint =>
      'Αριθμός γραμματοκιβωτίου από την επιλογή «Έλεγχος κατάστασης»';

  @override
  String get mailboxNumberInvalid =>
      'Εισάγετε μόνο αριθμούς και, προαιρετικά, ένα αρχικό σύμβολο +.';

  @override
  String get mailboxEnableWithNumber =>
      'Ενεργοποίηση με αριθμό τηλεφωνικής θυρίδας';

  @override
  String get mailboxCarrierHint =>
      'Οι κωδικοί λειτουργούν στα περισσότερα δίκτυα GSM και LTE. Ορισμένοι πάροχοι χρησιμοποιούν διαφορετικούς κωδικούς. Εάν χρειαστεί, ρωτήστε τον πάροχό σας.';

  @override
  String get mailboxSmsHint =>
      'Πολλοί πάροχοι επιτρέπουν επίσης την απενεργοποίηση των SMS για χαμένες κλήσεις χωρίς μήνυμα στις ρυθμίσεις του φωνητικού ταχυδρομείου.';

  @override
  String get mailboxFaq => 'Περισσότερες πληροφορίες στο PhoneBlock';

  @override
  String get mailboxDialerError =>
      'Δεν ήταν δυνατή η εκκίνηση της εφαρμογής τηλεφώνου.';

  @override
  String get mailboxLinkError => 'Δεν ήταν δυνατή η πρόσβαση στην ιστοσελίδα.';

  @override
  String get mailboxStorageError =>
      'Δεν ήταν δυνατή η αποθήκευση ή η φόρτωση του αριθμού του γραμματοκιβωτίου.';

  @override
  String get appTitle => 'PhoneBlock Mobile';

  @override
  String get settings => 'Ρυθμίσεις';

  @override
  String get deleteAll => 'Διαγραφή όλων';

  @override
  String get noCallsYet => 'Δεν έχουν φιλτραριστεί ακόμη κλήσεις';

  @override
  String get noCallsDescription =>
      'Το PhoneBlock θα ελέγχει αυτόματα τις εισερχόμενες κλήσεις και θα μπλοκάρει τις κλήσεις SPAM.';

  @override
  String get blocked => 'Αποκλεισμένο';

  @override
  String get accepted => 'Αποδεκτό';

  @override
  String get notBlocked => 'Δεν έχει μπλοκαριστεί';

  @override
  String get missed => 'Missed';

  @override
  String votes(int count) {
    return '$count ψήφων';
  }

  @override
  String get viewOnPhoneBlock => 'Εμφάνιση στο PhoneBlock';

  @override
  String get confirmDeleteAll => 'Διαγραφή όλων των φιλτραρισμένων κλήσεων;';

  @override
  String get confirmDeleteAllMessage =>
      'Αυτή η ενέργεια δεν μπορεί να αναιρεθεί.';

  @override
  String get cancel => 'Ακύρωση';

  @override
  String get delete => 'Διαγραφή';

  @override
  String get settingsTitle => 'Ρυθμίσεις';

  @override
  String get callScreening => 'Φιλτράρισμα κλήσεων';

  @override
  String get minSpamReports => 'Ελάχιστα μηνύματα SPAM';

  @override
  String minSpamReportsDescription(int count) {
    return 'Οι αριθμοί μπλοκάρονται από τα μηνύματα $count και μετά';
  }

  @override
  String get blockNumberRanges => 'Περιοχές αριθμών μπλοκ';

  @override
  String get blockNumberRangesDescription =>
      'Αποκλεισμός περιοχών με πολλά μηνύματα SPAM';

  @override
  String get minSpamReportsInRange => 'Ελάχιστα μηνύματα SPAM στην περιοχή';

  @override
  String minSpamReportsInRangeDescription(int count) {
    return 'Οι περιοχές μπλοκάρονται από τα μηνύματα $count και μετά';
  }

  @override
  String get about => 'Σχετικά με το';

  @override
  String get version => 'Έκδοση';

  @override
  String get developer => 'Προγραμματιστής';

  @override
  String get developerName => 'Bernhard Haumacher';

  @override
  String get diagnosticLog => 'Διαγνωστικό πρωτόκολλο';

  @override
  String get diagnosticLogShare => 'Μοιραστείτε το';

  @override
  String get diagnosticLogClear => 'Διαγραφή';

  @override
  String get diagnosticLogRefresh => 'Ανανέωση';

  @override
  String get diagnosticLogEmpty => 'Το αρχείο καταγραφής είναι άδειο.';

  @override
  String get diagnosticLogReadError =>
      '(Το αρχείο καταγραφής δεν είναι προς το παρόν αναγνώσιμο)';

  @override
  String get diagnosticLogClearConfirmTitle => 'Διαγραφή αρχείου καταγραφής;';

  @override
  String get diagnosticLogClearConfirmBody =>
      'Όλες οι καταχωρήσεις στο διαγνωστικό αρχείο καταγραφής διαγράφονται.';

  @override
  String get diagnosticLogShareSubject => 'Διαγνωστικό πρωτόκολλο PhoneBlock';

  @override
  String get website => 'Ιστοσελίδα';

  @override
  String get websiteUrl => 'phoneblock.net';

  @override
  String get sourceCode => 'Πηγαίος κώδικας';

  @override
  String get sourceCodeLicense => 'Ανοιχτός κώδικας (GPL-3.0)';

  @override
  String get reportProblem => 'Αναφέρετε ένα πρόβλημα';

  @override
  String get reportProblemSubtitle => 'Θέματα GitHub';

  @override
  String get aboutDescription =>
      'Το PhoneBlock είναι ένα έργο ανοιχτού κώδικα χωρίς παρακολούθηση και χωρίς διαφήμιση. Η υπηρεσία χρηματοδοτείται από δωρεές.';

  @override
  String get donate => 'Δωρεές';

  @override
  String pendingCallsNotification(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count νέες φιλτραρισμένες κλήσεις',
      one: '1 νέα φιλτραρισμένη κλήση',
    );
    return '$_temp0';
  }

  @override
  String get tapToOpen => 'Πατήστε για να ανοίξετε την εφαρμογή';

  @override
  String get setupWelcome => 'Καλώς ήρθατε στο PhoneBlock Mobile';

  @override
  String get setupPermissionsRequired => 'Απαιτούμενες άδειες';

  @override
  String get grantPermission => 'Χορήγηση άδειας';

  @override
  String get continue_ => 'Περαιτέρω';

  @override
  String get finish => 'Έτοιμο';

  @override
  String get loginRequired => 'Εγγραφή PhoneBlock';

  @override
  String get loginToPhoneBlock => 'Εγγραφή στο PhoneBlock';

  @override
  String get verifyingLogin => 'Η εγγραφή θα ελεγχθεί...';

  @override
  String get loginFailed => 'Η σύνδεση απέτυχε';

  @override
  String get loginSuccess => 'Επιτυχής εγγραφή!';

  @override
  String get reportAsLegitimate => 'Αναφορά ως νόμιμη';

  @override
  String get reportAsSpam => 'Αναφορά ως SPAM';

  @override
  String get viewOnPhoneBlockMenu => 'Προβολή στο PhoneBlock';

  @override
  String get copyNumber => 'Αριθμός αντιγράφου';

  @override
  String get numberCopied => 'Αριθμός που αντιγράφεται στο πρόχειρο';

  @override
  String get deleteCall => 'Διαγραφή';

  @override
  String get report => 'Αναφορά';

  @override
  String get notLoggedIn => 'Δεν έχει καταχωρηθεί. Παρακαλώ συνδεθείτε.';

  @override
  String reportedAsLegitimate(String phoneNumber) {
    return '$phoneNumber αναφέρθηκε ως νόμιμος';
  }

  @override
  String reportError(String error) {
    return 'Σφάλμα κατά την αναφορά: $error';
  }

  @override
  String get numberRejectedByServer =>
      'Ο αριθμός δεν έγινε αποδεκτός από τον διακομιστή. Παρακαλώ ελέγξτε τη μορφή.';

  @override
  String reportedAsSpam(String phoneNumber) {
    return '$phoneNumber αναφέρθηκε ως SPAM';
  }

  @override
  String get selectSpamCategory => 'Επιλέξτε την κατηγορία SPAM';

  @override
  String get errorDeletingAllCalls =>
      'Σφάλμα κατά τη διαγραφή όλων των κλήσεων';

  @override
  String get errorDeletingCall => 'Σφάλμα κατά την ακύρωση της κλήσης';

  @override
  String get notLoggedInShort => 'Δεν έχει καταχωρηθεί';

  @override
  String get errorOpeningPhoneBlock => 'Σφάλμα ανοίγματος του PhoneBlock.';

  @override
  String get permissionNotGranted => 'Η άδεια δεν έχει χορηγηθεί.';

  @override
  String get setupTitle => 'PhoneBlock Mobile - Εγκατάσταση';

  @override
  String get welcome => 'Καλώς ήρθατε στην';

  @override
  String get connectPhoneBlockAccount => 'Σύνδεση λογαριασμού PhoneBlock';

  @override
  String get permissions => 'Άδειες';

  @override
  String get allowCallFiltering => 'Επιτρέψτε το φιλτράρισμα των κλήσεων';

  @override
  String get done => 'Έτοιμο';

  @override
  String get setupComplete => 'Η εγκατάσταση ολοκληρώθηκε';

  @override
  String get minReportsCount => 'Ελάχιστος αριθμός μηνυμάτων';

  @override
  String callsBlockedAfterReports(int count) {
    return 'Οι κλήσεις μπλοκάρονται από $count μηνύματα';
  }

  @override
  String rangesBlockedAfterReports(int count) {
    return 'Οι περιοχές μπλοκάρονται από τα μηνύματα $count και μετά';
  }

  @override
  String get welcomeMessage =>
      'Καλώς ήρθατε στο PhoneBlock Mobile!\n\nΑυτή η εφαρμογή σας βοηθά να αποκλείσετε αυτόματα τις κλήσεις spam. Χρειάζεστε έναν δωρεάν λογαριασμό στο PhoneBlock.net.\n\nΣυνδέστε το λογαριασμό σας PhoneBlock για να συνεχίσετε:';

  @override
  String get connectToPhoneBlock => 'Συνδεθείτε με το PhoneBlock';

  @override
  String get connectedToPhoneBlock => 'Σύνδεση με το PhoneBlock';

  @override
  String get accountConnectedSuccessfully =>
      '✓ Ο λογαριασμός συνδέθηκε επιτυχώς';

  @override
  String get permissionsMessage =>
      'Για τον αυτόματο αποκλεισμό των κλήσεων spam, το PhoneBlock Mobile απαιτεί εξουσιοδότηση για τον έλεγχο των εισερχόμενων κλήσεων.\n\nΑυτή η εξουσιοδότηση απαιτείται για να λειτουργήσει η εφαρμογή:';

  @override
  String get permissionGranted => 'Χορήγηση άδειας';

  @override
  String get permissionGrantedSuccessfully => '✓ Άδεια χορηγήθηκε επιτυχώς';

  @override
  String get setupCompleteMessage =>
      'Η εγκατάσταση ολοκληρώθηκε!\n\nΤο PhoneBlock Mobile είναι τώρα έτοιμο να αποκλείσει τις κλήσεις spam. Η εφαρμογή ελέγχει αυτόματα τις εισερχόμενες κλήσεις και μπλοκάρει γνωστούς αριθμούς spam με βάση τη βάση δεδομένων του PhoneBlock.\n\nΠατήστε \"Έγινε\" για να μεταβείτε στην κύρια προβολή.';

  @override
  String get verifyingLoginTitle => 'Έλεγχος σύνδεσης';

  @override
  String get loginSuccessMessage => 'Σύνδεση επιτυχής!';

  @override
  String get redirectingToSetup => 'Προώθηση στην εγκατάσταση...';

  @override
  String tokenVerificationFailed(String error) {
    return 'Η επαλήθευση του Token απέτυχε: $error';
  }

  @override
  String get backToSetup => 'Επιστροφή στις εγκαταστάσεις';

  @override
  String get tokenBeingVerified => 'Το Token ελέγχεται...';

  @override
  String get failedToOpenPhoneBlock => 'Το PhoneBlock δεν μπόρεσε να ανοίξει.';

  @override
  String get ratingLegitimate => 'Νόμιμο';

  @override
  String get ratingAdvertising => 'Διαφήμιση';

  @override
  String get ratingSpam => 'SPAM';

  @override
  String get ratingPingCall => 'Κλήση Ping';

  @override
  String get ratingGamble => 'Διαγωνισμός';

  @override
  String get ratingFraud => 'Απάτη';

  @override
  String get ratingPoll => 'Έρευνα';

  @override
  String get noLoginTokenReceived => 'Δεν ελήφθη κουπόνι σύνδεσης.';

  @override
  String get settingSaved => 'Ρύθμιση αποθηκευμένη';

  @override
  String get errorSaving => 'Σφάλμα κατά την αποθήκευση';

  @override
  String ratePhoneNumber(String phoneNumber) {
    return 'Βαθμολογία $phoneNumber';
  }

  @override
  String reportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count καταγγελιών',
      one: '1 Καταγγελία',
    );
    return '$_temp0';
  }

  @override
  String rangeReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Καταγγελίες στην περιοχή αριθμών',
      one: '1 Καταγγελία στην περιοχή αριθμών',
    );
    return '$_temp0';
  }

  @override
  String legitimateReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Νόμιμα μηνύματα',
      one: '1 Νόμιμο μήνυμα',
    );
    return '$_temp0';
  }

  @override
  String get noReports => 'Δεν υπάρχουν μηνύματα';

  @override
  String todayTime(String time) {
    return 'Σήμερα, $time';
  }

  @override
  String yesterdayTime(String time) {
    return 'Χθες, $time';
  }

  @override
  String get callHistoryRetention => 'Αποθήκευση ιστορικού κλήσεων';

  @override
  String retentionPeriodDescription(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: 'Διατήρηση κλήσεων $days ημέρες',
      one: 'Διατήρηση κλήσεων 1 ημέρα',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfinite => 'Κρατήστε όλες τις κλήσεις';

  @override
  String retentionDays(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: '$days ημέρες',
      one: '1 ημέρα',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfiniteOption => 'Απεριόριστα';

  @override
  String get addCommentSpam => 'Προσθέστε σχόλιο (προαιρετικό)';

  @override
  String get commentHintSpam =>
      'Γιατί αυτό είναι spam; Για ποιο λόγο έγινε η κλήση; Παρακαλώ παραμείνετε ευγενικοί.';

  @override
  String get addCommentLegitimate => 'Προσθέστε σχόλιο (προαιρετικό)';

  @override
  String get commentHintLegitimate =>
      'Γιατί αυτό είναι νόμιμο; Ποιος σας τηλεφώνησε; Παρακαλώ παραμείνετε ευγενικοί.';

  @override
  String get serverSettings => 'Ρυθμίσεις διακομιστή';

  @override
  String get serverSettingsDescription =>
      'Διαχείριση των ρυθμίσεων του λογαριασμού σας PhoneBlock';

  @override
  String get searchNumber => 'Αριθμός αναζήτησης';

  @override
  String get searchPhoneNumber => 'Αναζήτηση αριθμού τηλεφώνου';

  @override
  String get enterPhoneNumber => 'Εισάγετε τον αριθμό τηλεφώνου';

  @override
  String get phoneNumberHint => 'π.χ. +49 123 456789';

  @override
  String get search => 'Αναζήτηση';

  @override
  String get invalidPhoneNumber =>
      'Παρακαλώ εισάγετε έναν έγκυρο αριθμό τηλεφώνου';

  @override
  String get blacklistTitle => 'Μαύρη λίστα';

  @override
  String get blacklistDescription => 'Αριθμοί που έχουν μπλοκαριστεί από εσάς';

  @override
  String get whitelistTitle => 'Λευκή λίστα';

  @override
  String get whitelistDescription => 'Αριθμοί που έχετε επισημάνει ως νόμιμους';

  @override
  String get blacklistEmpty => 'Η μαύρη λίστα σας είναι άδεια';

  @override
  String get whitelistEmpty => 'Η λευκή σας λίστα είναι άδεια';

  @override
  String get blacklistEmptyHelp =>
      'Προσθέστε αριθμούς αναφέροντας ανεπιθύμητες κλήσεις ως spam.';

  @override
  String get whitelistEmptyHelp =>
      'Προσθέστε αριθμούς αναφέροντας αποκλεισμένες κλήσεις ως νόμιμες.';

  @override
  String get errorLoadingList => 'Σφάλμα φόρτωσης της λίστας';

  @override
  String get numberRemovedFromList => 'Αριθμός που αφαιρέθηκε';

  @override
  String get errorRemovingNumber => 'Σφάλμα κατά την αφαίρεση του αριθμού';

  @override
  String get confirmRemoval => 'Επιβεβαίωση αφαίρεσης';

  @override
  String confirmRemoveFromBlacklist(Object phone) {
    return 'Αφαίρεση του $phone από τη μαύρη λίστα;';
  }

  @override
  String confirmRemoveFromWhitelist(Object phone) {
    return 'Αφαίρεση του $phone από τη λευκή λίστα;';
  }

  @override
  String get remove => 'Αφαιρέστε το';

  @override
  String get retry => 'Δοκιμάστε ξανά';

  @override
  String get editComment => 'Επεξεργασία σχολίου';

  @override
  String get commentLabel => 'Σχόλιο';

  @override
  String get commentHint => 'Προσθέστε μια σημείωση σε αυτόν τον αριθμό';

  @override
  String get save => 'Αποθήκευση';

  @override
  String get commentUpdated => 'Σχόλιο ενημερωμένο';

  @override
  String get errorUpdatingComment => 'Σφάλμα κατά την ενημέρωση του σχολίου';

  @override
  String get notificationsTitle => 'Ειδοποιήσεις';

  @override
  String get notificationsDescription =>
      'Εμφάνιση ειδοποιήσεων για φιλτραρισμένες κλήσεις';

  @override
  String get appearance => 'Εμφάνιση';

  @override
  String get themeMode => 'Σχεδιασμός';

  @override
  String get themeModeDescription => 'Επιλέξτε ένα ανοιχτό ή σκούρο σχέδιο';

  @override
  String get themeModeSystem => 'Πρότυπο συστήματος';

  @override
  String get themeModeLight => 'Φως';

  @override
  String get themeModeDark => 'Σκούρο';

  @override
  String get experimentalFeatures => 'Πειραματικές λειτουργίες';

  @override
  String get answerbotFeature => 'Αυτόματος τηλεφωνητής (Answerbot)';

  @override
  String get answerbotFeatureDescription =>
      'Πειραματικό: Διαχείριση του τηλεφωνητή SPAM για το Fritz!Box στην εφαρμογή';

  @override
  String get answerbotMenuTitle => 'Τηλεφωνητής';

  @override
  String get answerbotMenuDescription => 'Διαχείριση του τηλεφωνητή SPAM';

  @override
  String potentialSpamLabel(String rating) {
    return 'Ύποπτο: $rating';
  }

  @override
  String get statistics => 'Στατιστικά στοιχεία';

  @override
  String get blockedCallsCount => 'Αποκλεισμένες κλήσεις';

  @override
  String get suspiciousCallsCount => 'Ύποπτες κλήσεις';

  @override
  String get fritzboxTitle => 'Fritz!Box';

  @override
  String get fritzboxConnected => 'Συνδεδεμένο και προστατευμένο';

  @override
  String get fritzboxConnectedPlain => 'Συνδεδεμένο';

  @override
  String get fritzboxOffline => 'Δεν είναι διαθέσιμο';

  @override
  String get fritzboxError => 'Σφάλμα σύνδεσης';

  @override
  String get fritzboxNotConfiguredShort => 'Δεν έχει ρυθμιστεί';

  @override
  String get fritzboxNotConfigured => 'Δεν έχει ρυθμιστεί το Fritz!Box';

  @override
  String get fritzboxNotConfiguredDescription =>
      'Συνδέστε το Fritz!Box για να βλέπετε κλήσεις από το σταθερό σας τηλέφωνο.';

  @override
  String get fritzboxConnect => 'Συνδέστε το Fritz!Box';

  @override
  String get fritzboxDisconnect => 'Αποσυνδέστε το Fritz!Box';

  @override
  String get fritzboxDisconnectTitle => 'Αποσυνδέστε το κουτί Fritz!';

  @override
  String get fritzboxDisconnectMessage =>
      'Οι αποθηκευμένες κλήσεις και τα δεδομένα πρόσβασης διαγράφονται.';

  @override
  String get fritzboxSyncNow => 'Συγχρονισμός τώρα';

  @override
  String get fritzboxSyncDescription =>
      'Ανάκτηση της λίστας κλήσεων από το Fritz!';

  @override
  String get fritzboxLogKnownCallers => 'Καταγραφή γνωστών καλούντων';

  @override
  String get fritzboxLogKnownCallersDescription =>
      'Εμφάνιση κλήσεων από αριθμούς του τηλεφωνικού καταλόγου του Fritz!Box στη λίστα κλήσεων';

  @override
  String get fritzboxCallFilter => 'Φιλτράρισμα λίστας κλήσεων';

  @override
  String get fritzboxCallFilterAll => 'Όλες οι κλήσεις';

  @override
  String get fritzboxCallFilterTo => 'Κλήσεις προς';

  @override
  String get fritzboxCallFilterBy => 'Αποδεχθεί από';

  @override
  String get fritzboxCallFilterMobile => 'Κινητό τηλέφωνο';

  @override
  String get fritzboxCallFilterMissed => 'Χαμένες κλήσεις';

  @override
  String get fritzboxCallFilterHint =>
      'Εάν δεν έχει γίνει καμία επιλογή σε μια ομάδα, εμφανίζονται όλες οι κλήσεις.';

  @override
  String get fritzboxCallFilterGone => 'Δεν υπάρχει πλέον στο Fritz!Box';

  @override
  String get fritzboxCallFilterRefused =>
      'Το Fritz!Box αρνήθηκε να παρέχει πληροφορίες σχετικά με τους αριθμούς κλήσεων και τις συσκευές.';

  @override
  String get fritzboxCallFilterFailed =>
      'Δεν ήταν δυνατή η ανάκτηση των αριθμών κλήσεων και των συσκευών του Fritz!Box.';

  @override
  String get fritzboxCallFilterFallback =>
      'Προτείνονται οι εγγραφές από προηγούμενες κλήσεις.';

  @override
  String get callListFiltered => 'Φιλτραρισμένα';

  @override
  String get callListChangeFilter => 'Αλλαγή φίλτρου';

  @override
  String get callListNoMatchingCalls =>
      'Δεν υπάρχουν κλήσεις για αυτό το φίλτρο.';

  @override
  String fritzboxSyncComplete(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count συγχρονισμένων νέων κλήσεων',
      one: '1 νέα συγχρονισμένη κλήση',
      zero: 'Δεν υπάρχουν νέες κλήσεις',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxSyncError => 'Σφάλμα κατά τον συγχρονισμό';

  @override
  String get fritzboxVersion => 'Έκδοση FRITZ!OS';

  @override
  String get fritzboxHost => 'Διεύθυνση';

  @override
  String get fritzboxCachedCalls => 'Αποθηκευμένες κλήσεις';

  @override
  String get fritzboxLastSync => 'Τελευταίος συγχρονισμός';

  @override
  String get fritzboxJustNow => 'Μόλις τώρα';

  @override
  String fritzboxMinutesAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Πριν από $count λεπτά',
      one: '1 λεπτό πριν',
    );
    return '$_temp0';
  }

  @override
  String fritzboxHoursAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count ώρες πριν',
      one: '1 ώρα πριν',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxWizardTitle => 'Συνδέστε το Fritz!Box';

  @override
  String get fritzboxStepDetection => 'Βρείτε το Fritz!Box';

  @override
  String get fritzboxStepDetectionSubtitle => 'Αυτόματη αναζήτηση στο δίκτυο';

  @override
  String get fritzboxStepLogin => 'Συνδεθείτε';

  @override
  String get fritzboxStepLoginSubtitle => 'Εισαγωγή δεδομένων πρόσβασης';

  @override
  String get fritzboxSearching => 'Αναζήτηση για Fritz!Box...';

  @override
  String get fritzboxNotFound => 'Fritz!Box δεν βρέθηκε';

  @override
  String get fritzboxNotFoundDescription =>
      'Το Fritz!Box δεν βρέθηκε αυτόματα. Παρακαλούμε εισάγετε τη διεύθυνση χειροκίνητα.';

  @override
  String get fritzboxHostLabel => 'Διεύθυνση Fritz!Box';

  @override
  String get fritzboxRetrySearch => 'Αναζήτηση ξανά';

  @override
  String get fritzboxManualConnect => 'Συνδέστε το';

  @override
  String get fritzboxEnterAddressManually => 'Μη αυτόματη εισαγωγή διεύθυνσης';

  @override
  String get fritzboxInvalidAddress =>
      'Μη έγκυρη διεύθυνση. Παρακαλώ εισάγετε μια διεύθυνση IP ή ένα όνομα κεντρικού υπολογιστή.';

  @override
  String get fritzboxChooseDevice =>
      'Εντοπίστηκαν πολλές συσκευές. Παρακαλώ επιλέξτε το Fritz!Box σας.';

  @override
  String get localNetworkRationale =>
      'Για να εντοπίσει το Fritz!Box και να επικοινωνήσει μαζί του, το PhoneBlock χρειάζεται πρόσβαση στο οικιακό σας δίκτυο.';

  @override
  String get localNetworkAllow => 'Να επιτραπεί η πρόσβαση';

  @override
  String get localNetworkDenied =>
      'Δεν επιτρέπεται η πρόσβαση στο οικιακό δίκτυο';

  @override
  String get localNetworkOpenSettings => 'Άνοιγμα ρυθμίσεων';

  @override
  String get fritzboxLoginDescription =>
      'Εισάγετε τα δεδομένα πρόσβασης του Fritz!Box. Μπορείτε να τα βρείτε στο περιβάλλον εργασίας χρήστη του Fritz!Box στην ενότητα Σύστημα > Fritz!Box user.';

  @override
  String get fritzboxShowUsername => 'Εισάγετε το όνομα χρήστη';

  @override
  String get fritzboxShowUsernameHint =>
      'Συνήθως χρησιμοποιείται ο προεπιλεγμένος χρήστης';

  @override
  String get fritzboxUsernameLabel => 'Όνομα χρήστη';

  @override
  String get fritzboxPasswordLabel => 'Κωδικός πρόσβασης';

  @override
  String get fritzboxCredentialsNote =>
      'Τα δεδομένα πρόσβασής σας αποθηκεύονται με ασφάλεια στη συσκευή σας.';

  @override
  String get fritzboxTestAndSave => 'Δοκιμές και αποθήκευση';

  @override
  String get fritzboxConnectionFailed =>
      'Η σύνδεση απέτυχε. Ελέγξτε τα δεδομένα πρόσβασης.';

  @override
  String get fritzboxFillAllFields => 'Παρακαλούμε συμπληρώστε όλα τα πεδία.';

  @override
  String get fritzboxOfflineBanner =>
      'Fritz! κουτί δεν είναι προσβάσιμο - εμφάνιση αποθηκευμένων κλήσεων';

  @override
  String get sourceMobile => 'Κινητό';

  @override
  String get sourceFritzbox => 'Fritz!Box';

  @override
  String get fritzboxStepBlocklist => 'Προστασία από spam';

  @override
  String get fritzboxStepBlocklistSubtitle => 'Ρύθμιση λίστας μπλοκαρίσματος';

  @override
  String get fritzboxBlocklistDescription =>
      'Επιλέξτε τον τρόπο με τον οποίο το Fritz!Box σας θα πρέπει να προστατεύεται από κλήσεις spam.';

  @override
  String get fritzboxCardDavTitle => 'Λίστα αποκλεισμού CardDAV';

  @override
  String get fritzboxCardDavDescription =>
      'Το Fritz!Box συγχρονίζει τη λίστα αποκλεισμού απευθείας με το PhoneBlock. Συνιστάται για το FRITZ!OS 7.20+.';

  @override
  String get fritzboxSkipBlocklist => 'Ρύθμιση αργότερα';

  @override
  String get fritzboxSkipBlocklistDescription =>
      'Μπορείτε να ενεργοποιήσετε την προστασία από ανεπιθύμητη αλληλογραφία αργότερα στις ρυθμίσεις.';

  @override
  String get fritzboxVersionTooOldForCardDav =>
      'Το CardDAV απαιτεί FRITZ!OS 7.20 ή νεότερη έκδοση. Το Fritz!Box σας έχει παλαιότερη έκδοση.';

  @override
  String get fritzboxFinishSetup => 'Οριστικοποίηση της εγκατάστασης';

  @override
  String get fritzboxPhoneBlockNotLoggedIn =>
      'Συνδεθείτε πρώτα στο PhoneBlock.';

  @override
  String get fritzboxCannotGetUsername =>
      'Το όνομα χρήστη PhoneBlock δεν μπόρεσε να ανακτηθεί.';

  @override
  String get fritzboxBlocklistConfigFailed =>
      'Η λίστα αποκλεισμού δεν μπόρεσε να δημιουργηθεί.';

  @override
  String get fritzboxNeedsSettingsRight =>
      'Για αυτό, ο χρήστης του Fritz!Box χρειάζεται το δικαίωμα «Ρυθμίσεις Fritz!Box».';

  @override
  String get fritzboxCardDavStatus => 'Κατάσταση CardDAV';

  @override
  String get fritzboxCardDavStatusSynced => 'Συγχρονισμένο';

  @override
  String get fritzboxCardDavStatusPending => 'Εκκρεμεί ο συγχρονισμός';

  @override
  String get fritzboxCardDavStatusError => 'Σφάλμα συγχρονισμού';

  @override
  String get fritzboxCardDavStatusDisabled => 'Απενεργοποιημένο';

  @override
  String get fritzboxCardDavNote =>
      'Το Fritz!Box συγχρονίζει τον τηλεφωνικό κατάλογο μία φορά την ημέρα τα μεσάνυχτα.';

  @override
  String get fritzboxBlocklistMode => 'Λειτουργία προστασίας από spam';

  @override
  String get fritzboxBlocklistModeCardDav => 'CardDAV (αυτόματος συγχρονισμός)';

  @override
  String get fritzboxBlocklistModeNone => 'Δεν έχει ενεργοποιηθεί';

  @override
  String get fritzboxEnableCardDav => 'Ενεργοποίηση CardDAV';

  @override
  String get fritzboxEnableCardDavDescription =>
      'Συγχρονισμός της λίστας αποκλεισμού spam απευθείας με το Fritz!Box';

  @override
  String get fritzboxCardDavEnabled =>
      'Ενεργοποιημένη λίστα αποκλεισμού CardDAV';

  @override
  String get fritzboxDisableCardDav => 'Κατάργηση λίστας μπλοκ';

  @override
  String get fritzboxDisableCardDavTitle => 'Κατάργηση λίστας αποκλεισμού;';

  @override
  String get fritzboxDisableCardDavMessage =>
      'Η λίστα μπλοκαρίσματος αφαιρείται από το Fritz!';

  @override
  String get fritzboxDisable => 'Αφαιρέστε το';

  @override
  String get fritzboxCardDavDisabled => 'Η λίστα αποκλεισμού αφαιρέθηκε';

  @override
  String get fritzboxAnswerbotTitle => 'Τηλεφωνητής';

  @override
  String get fritzboxAnswerbotActive => 'Ενεργός τηλεφωνητής';

  @override
  String get fritzboxAnswerbotPaused => 'Ο αυτόματος τηλεφωνητής διακόπηκε';

  @override
  String get fritzboxAnswerbotNotRegistered =>
      'Ο αυτόματος τηλεφωνητής δεν είναι συνδεδεμένος';

  @override
  String get fritzboxAnswerbotEnabling => 'Ενεργοποίηση τηλεφωνητή...';

  @override
  String get fritzboxAnswerbotDescription =>
      'Οι κλήσεις SPAM απαντώνται αυτόματα από τον τηλεφωνητή του PhoneBlock.';

  @override
  String get fritzboxEnableAnswerbot => 'Ενεργοποίηση τηλεφωνητή';

  @override
  String get fritzboxEnableAnswerbotDescription =>
      'Να απαντούν αυτόματα οι κλήσεις SPAM από τον τηλεφωνητή του PhoneBlock';

  @override
  String get fritzboxDisableAnswerbot => 'Αφαιρέστε τον τηλεφωνητή';

  @override
  String get fritzboxDisableAnswerbotTitle => 'Να αφαιρέσετε τον τηλεφωνητή;';

  @override
  String get fritzboxDisableAnswerbotMessage =>
      'Ο τηλεφωνητής PhoneBlock αφαιρείται από το Fritz!Box και απενεργοποιείται στο διακομιστή.';

  @override
  String get fritzboxAnswerbotEnabled => 'Ενεργοποιημένος τηλεφωνητής';

  @override
  String get fritzboxAnswerbotDisabled => 'Απενεργοποιημένος τηλεφωνητής';

  @override
  String get fritzboxAnswerbotSetupFailed =>
      'Ο τηλεφωνητής δεν μπορούσε να ρυθμιστεί.';

  @override
  String get fritzboxAnswerbotStepCreating => 'Δημιουργία τηλεφωνητή...';

  @override
  String get fritzboxAnswerbotStepDetecting =>
      'Ελέγξτε την εξωτερική πρόσβαση...';

  @override
  String get fritzboxAnswerbotStepDynDns => 'Διαμόρφωση του DynDNS...';

  @override
  String get fritzboxAnswerbotStepWaitingDynDns =>
      'Αναμονή για εγγραφή στο DynDNS...';

  @override
  String get fritzboxAnswerbotStepSip => 'Εγγραφή συσκευής SIP...';

  @override
  String get fritzboxAnswerbotStepInternetAccess =>
      'Ενεργοποιήστε την πρόσβαση στο Internet...';

  @override
  String get fritzboxAnswerbotStepEnabling => 'Ενεργοποίηση τηλεφωνητή...';

  @override
  String get fritzboxAnswerbotStepWaiting => 'Αναμονή για εγγραφή...';

  @override
  String get fritzboxAnswerbotSetupTitle => 'Ρύθμιση τηλεφωνητή';

  @override
  String get fritzboxAnswerbotSetupSuccess =>
      'Ο αυτόματος τηλεφωνητής έχει ρυθμιστεί με επιτυχία και είναι τώρα ενεργός.';

  @override
  String fritzboxAnswerbotSetupErrorDetail(String error) {
    return 'Σφάλμα: $error';
  }

  @override
  String get fritzboxAnswerbotStepSecondFactor =>
      'Επιβεβαιώστε την πρόσβαση στο Fritz!Box σας...';

  @override
  String get fritzboxSecondFactorButton =>
      'Πατήστε οποιοδήποτε κουμπί στο Fritz!Box';

  @override
  String fritzboxSecondFactorDtmf(String code) {
    return 'Ή πληκτρολογήστε $code σε ένα συνδεδεμένο τηλέφωνο.';
  }

  @override
  String get fritzboxAnswerbotSettings => 'Ρυθμίσεις Answerbot';

  @override
  String get wildcardRulesHeader => 'Κανόνες Wildcard';

  @override
  String get blockedNumbersHeader => 'Αποκλεισμένοι αριθμοί';

  @override
  String get addNumber => 'Προσθέστε αριθμό';

  @override
  String get phoneNumberLabel => 'Αριθμός τηλεφώνου';

  @override
  String get wildcardToggle => 'Εύρος αριθμού μπλοκ';

  @override
  String get wildcardOnlyBlacklist =>
      'Οι χαρακτήρες μπαλαντέρ (*) επιτρέπονται μόνο στη λίστα αποκλεισμού.';

  @override
  String get wildcardHint =>
      'Αποκλείει όλους τους αριθμούς που αρχίζουν με αυτό το πρόθεμα';

  @override
  String get wildcardTooShort =>
      'Το πρόθεμα πρέπει να περιέχει τουλάχιστον έναν κωδικό χώρας (π.χ. +43)';

  @override
  String get wildcardInvalidFormat =>
      'Μη έγκυρη μορφή αριθμού. Χρησιμοποιήστε διεθνή κωδικό κλήσης (π.χ. +43 ή 0043).';

  @override
  String get wildcardDuplicate =>
      'Αυτή η σειρά αριθμών είναι ήδη μπλοκαρισμένη.';

  @override
  String get wildcardAdded => 'Εύρος αριθμών μπλοκαρισμένο';

  @override
  String get wildcardRemoved => 'Ο κανόνας Wildcard καταργήθηκε';

  @override
  String get wildcardAddFailed =>
      'Δεν ήταν δυνατή η κλείδωση του εύρους αριθμών: Το PhoneBlock δεν είναι προσβάσιμο. Παρακαλώ δοκιμάστε ξανά αργότερα.';

  @override
  String get wildcardRemoveFailed =>
      'Δεν ήταν δυνατή η διαγραφή του κανόνα με χαρακτήρες μπαλαντέρ: Το PhoneBlock δεν είναι προσβάσιμο. Παρακαλώ δοκιμάστε ξανά αργότερα.';

  @override
  String confirmRemoveWildcard(String prefix) {
    return 'Πραγματικά καταργήστε τον κανόνα μπαλαντέρ $prefix*;';
  }

  @override
  String get numberAdded => 'Αριθμός που προστέθηκε στη μαύρη λίστα';

  @override
  String get addCommentWildcard => 'Προσθέστε σχόλιο (προαιρετικό)';

  @override
  String get commentHintWildcard =>
      'Γιατί μπλοκάρετε αυτή την περιοχή αριθμών;';

  @override
  String get next => 'Περαιτέρω';

  @override
  String get add => 'Προσθέστε';

  @override
  String get onPersonalBlocklist => 'Στη λίστα αποκλεισμού σας';

  @override
  String get wildcardBlocked => 'Κανόνας Wildcard';

  @override
  String matchedWildcardFilter(String prefix) {
    return 'Φίλτρο: $prefix';
  }

  @override
  String get blocklistCache => 'Προσωρινή μνήμη αποκλεισμού';

  @override
  String blocklistCachedEntries(int count) {
    return '$count αριθμοί';
  }

  @override
  String blocklistLastSync(String time) {
    return 'Τελευταίος συγχρονισμός';
  }

  @override
  String get blocklistLastSyncNever => 'Ποτέ';

  @override
  String blocklistLastSyncAgoDays(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Ημέρες',
      one: 'Ημέρα',
    );
    return 'πριν $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoHours(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Ώρες',
      one: 'Ώρα',
    );
    return 'πριν $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoMinutes(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'λεπτά',
      one: 'Λεπτό',
    );
    return 'πριν $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoSeconds(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Δευτερόλεπτα',
      one: 'Δεύτερο',
    );
    return 'πριν $count $_temp0';
  }

  @override
  String get blocklistVersion => 'Έκδοση';

  @override
  String get blocklistSyncNow => 'Συγχρονισμός τώρα';

  @override
  String get blocklistSyncing => 'Συγχρονισμός...';

  @override
  String get blocklistSyncSuccess => 'Επιτυχής συγχρονισμός λίστας αποκλεισμού';

  @override
  String get blocklistSyncFailed => 'Αποτυχία συγχρονισμού λίστας αποκλεισμού';

  @override
  String personalizedAddedDate(String date) {
    return 'Προστέθηκε: $date';
  }

  @override
  String get countryFilterTitle => 'Αποκλεισμός κλήσεων από το εξωτερικό';

  @override
  String get countryFilterDescription =>
      'Διέρχονται μόνο οι κλήσεις από τις επιτρεπόμενες χώρες.';

  @override
  String get countryFilterOff => 'Απενεργοποιημένο';

  @override
  String get allowedCountries => 'Επιτρεπόμενες χώρες';

  @override
  String get addCountry => 'Προσθήκη χώρας';

  @override
  String get searchCountry => 'Αναζήτηση χώρας ή κωδικού χώρας';

  @override
  String countrySharedCallingCode(String countries) {
    return 'Ισχύει επίσης για $countries';
  }

  @override
  String get countryFilterKeepOne =>
      'Πρέπει να παραμείνει τουλάχιστον μία επιτρεπόμενη χώρα.';

  @override
  String get countryFilterBlocked => 'Φίλτρο χωρών';

  @override
  String get blockHiddenNumbers => 'Αποκλεισμός κλήσεων με απόκρυψη αριθμού';

  @override
  String get blockHiddenNumbersDescription =>
      'Οι κλήσεις χωρίς εμφανιζόμενο αριθμό απορρίπτονται.';

  @override
  String get hiddenNumber => 'Απόκρυφος αριθμός';

  @override
  String get hiddenNumberBlocked => 'Ανώνυμος';

  @override
  String get addContact => 'Δημιουργία επαφής';

  @override
  String get addContactTitle => 'Δημιουργία επαφής στο Fritz!Box';

  @override
  String get addContactName => 'Όνομα';

  @override
  String get addContactNameRequired => 'Παρακαλώ εισάγετε ένα όνομα.';

  @override
  String get addContactNumberType => 'Τύπος αριθμού';

  @override
  String get numberTypeHome => 'Ιδιωτικό';

  @override
  String get numberTypeMobile => 'Κινητό';

  @override
  String get numberTypeWork => 'Επαγγελματική χρήση';

  @override
  String get numberTypeFaxHome => 'Ιδιωτικό φαξ';

  @override
  String get numberTypeFaxWork => 'Επαγγελματικό φαξ';

  @override
  String get addContactVip => 'Σημαντικό πρόσωπο (VIP)';

  @override
  String get addContactPhonebook => 'Τηλεφωνικός κατάλογος';

  @override
  String get addContactChangePhonebook => 'Αλλαγή';

  @override
  String phonebookReadOnly(String name) {
    return '$name (συγχρονισμένο, προστατευμένο από εγγραφή)';
  }

  @override
  String get addContactPickPhonebook =>
      'Παρακαλώ επιλέξτε τον τηλεφωνικό κατάλογο στον οποίο θα καταχωρηθεί η επαφή.';

  @override
  String get addContactNotWritable =>
      'Αυτός ο τηλεφωνικός κατάλογος είναι συγχρονισμένος και προστατευμένος από εγγραφή. Παρακαλώ επιλέξτε έναν άλλο.';

  @override
  String get addContactPhonebookMoved =>
      'Ο αποθηκευμένος τηλεφωνικός κατάλογος δεν υπάρχει πλέον. Παρακαλώ, επιλέξτε ξανά.';

  @override
  String get addContactNoWritablePhonebook =>
      'Το Fritz!Box δεν διαθέτει τηλεφωνικό κατάλογο στον οποίο μπορούν να καταχωρηθούν επαφές.';

  @override
  String get addContactPhonebooksUnreadable =>
      'Δεν ήταν δυνατή η ανάγνωση των τηλεφωνικών καταλόγων του Fritz!Box. Παρακαλώ, δοκιμάστε ξανά αργότερα.';

  @override
  String addContactError(String error) {
    return 'Δεν ήταν δυνατή η δημιουργία της επαφής: $error';
  }

  @override
  String contactAdded(String name) {
    return 'Το $name καταχωρήθηκε στον τηλεφωνικό κατάλογο του Fritz!Box.';
  }

  @override
  String get fritzboxNotReachableForContact =>
      'Το Fritz!Box δεν είναι προσβάσιμο. Οι επαφές για κλήσεις Fritz!Box μπορούν να δημιουργηθούν μόνο στο οικιακό δίκτυο.';

  @override
  String get noContactsApp =>
      'Δεν βρέθηκε εφαρμογή «Επαφές» με την οποία να μπορεί να δημιουργηθεί η επαφή.';
}
