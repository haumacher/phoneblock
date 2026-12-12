// ignore: unused_import
import 'package:intl/intl.dart' as intl;
import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for English (`en`).
class AppLocalizationsEn extends AppLocalizations {
  AppLocalizationsEn([String locale = 'en']) : super(locale);

  @override
  String get mailboxForwardingTitle => 'Mailbox for Blocked Calls';

  @override
  String get mailboxForwardingSubtitle =>
      'Check or change call forwarding when busy';

  @override
  String get mailboxForwardingExplanation =>
      'PhoneBlock blocks calls from blocked numbers. Your mobile network then signals to the caller that the line is busy and may forward the call to your voicemail.';

  @override
  String get mailboxForwardingTradeoff =>
      'If you disable busy forwarding only, call forwarding for unanswered calls and when you are unreachable remains unchanged. Callers whose calls you reject yourself will also hear a busy signal and will not be directed to your voicemail.';

  @override
  String get mailboxForwardingReminder =>
      'Before turning off forwarding, check the status and note the mailbox number displayed. You can save it below so you can turn it back on later. The buttons open the Phone app with the appropriate code; tap “Call” there.';

  @override
  String get mailboxCheckStatus => 'Check status';

  @override
  String get mailboxDisableBusy => 'Disable mailbox when busy';

  @override
  String get mailboxEnableBusy => 'Turn it back on (undo)';

  @override
  String get mailboxFallbackTitle => 'If forwarding cannot be reactivated';

  @override
  String get mailboxNumberHint => 'Mailbox number from \"Check Status\"';

  @override
  String get mailboxNumberInvalid =>
      'Enter only digits and, optionally, a leading +.';

  @override
  String get mailboxEnableWithNumber => 'Activate with a mailbox number';

  @override
  String get mailboxCarrierHint =>
      'The codes work on most GSM and LTE networks. Some carriers use different codes. If necessary, check with your carrier.';

  @override
  String get mailboxSmsHint =>
      'Many providers also allow you to disable text messages about missed calls without a message in your voicemail settings.';

  @override
  String get mailboxFaq => 'More information on PhoneBlock';

  @override
  String get mailboxDialerError => 'The Phone app could not be opened.';

  @override
  String get mailboxLinkError => 'The webpage could not be opened.';

  @override
  String get mailboxStorageError =>
      'The mailbox number could not be saved or loaded.';

  @override
  String get appTitle => 'PhoneBlock Mobile';

  @override
  String get settings => 'Settings';

  @override
  String get deleteAll => 'Delete all';

  @override
  String get noCallsYet => 'No calls filtered yet';

  @override
  String get noCallsDescription =>
      'PhoneBlock will automatically check incoming calls and block SPAM calls.';

  @override
  String get blocked => 'Blocked';

  @override
  String get accepted => 'Accepted';

  @override
  String get notBlocked => 'Not blocked';

  @override
  String get missed => 'Missed';

  @override
  String votes(int count) {
    return '$count votes';
  }

  @override
  String get viewOnPhoneBlock => 'View on PhoneBlock';

  @override
  String get confirmDeleteAll => 'Delete all filtered calls?';

  @override
  String get confirmDeleteAllMessage => 'This action cannot be undone.';

  @override
  String get cancel => 'Cancel';

  @override
  String get delete => 'Delete';

  @override
  String get settingsTitle => 'Settings';

  @override
  String get callScreening => 'Call Screening';

  @override
  String get minSpamReports => 'Minimum SPAM reports';

  @override
  String minSpamReportsDescription(int count) {
    return 'Numbers will be blocked after $count reports';
  }

  @override
  String get blockNumberRanges => 'Block number ranges';

  @override
  String get blockNumberRangesDescription =>
      'Block ranges with many SPAM reports';

  @override
  String get minSpamReportsInRange => 'Minimum SPAM reports in range';

  @override
  String minSpamReportsInRangeDescription(int count) {
    return 'Ranges will be blocked after $count reports';
  }

  @override
  String get about => 'About';

  @override
  String get version => 'Version';

  @override
  String get developer => 'Developer';

  @override
  String get developerName => 'Bernhard Haumacher';

  @override
  String get diagnosticLog => 'Diagnostic protocol';

  @override
  String get diagnosticLogShare => 'Share';

  @override
  String get diagnosticLogClear => 'Delete';

  @override
  String get diagnosticLogRefresh => 'Refresh';

  @override
  String get diagnosticLogEmpty => 'The log is empty.';

  @override
  String get diagnosticLogReadError => '(Log file currently not readable)';

  @override
  String get diagnosticLogClearConfirmTitle => 'Delete log?';

  @override
  String get diagnosticLogClearConfirmBody =>
      'All entries in the diagnostic log are removed.';

  @override
  String get diagnosticLogShareSubject => 'PhoneBlock diagnostic protocol';

  @override
  String get website => 'Website';

  @override
  String get websiteUrl => 'phoneblock.net';

  @override
  String get sourceCode => 'Source Code';

  @override
  String get sourceCodeLicense => 'Open Source (GPL-3.0)';

  @override
  String get reportProblem => 'Report a problem';

  @override
  String get reportProblemSubtitle => 'GitHub Issues';

  @override
  String get aboutDescription =>
      'PhoneBlock is an open-source project without tracking and without ads. The service is funded by donations.';

  @override
  String get donate => 'Donate';

  @override
  String pendingCallsNotification(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count new filtered calls',
      one: '1 new filtered call',
    );
    return '$_temp0';
  }

  @override
  String get tapToOpen => 'Tap to open the app';

  @override
  String get setupWelcome => 'Welcome to PhoneBlock Mobile';

  @override
  String get setupPermissionsRequired => 'Required Permissions';

  @override
  String get grantPermission => 'Grant Permission';

  @override
  String get continue_ => 'Continue';

  @override
  String get finish => 'Finish';

  @override
  String get loginRequired => 'PhoneBlock Login';

  @override
  String get loginToPhoneBlock => 'Login to PhoneBlock';

  @override
  String get verifyingLogin => 'Verifying login...';

  @override
  String get loginFailed => 'Login failed';

  @override
  String get loginSuccess => 'Login successful!';

  @override
  String get reportAsLegitimate => 'Report as legitimate';

  @override
  String get reportAsSpam => 'Report as SPAM';

  @override
  String get viewOnPhoneBlockMenu => 'View on PhoneBlock';

  @override
  String get copyNumber => 'Copy number';

  @override
  String get numberCopied => 'Number copied to clipboard';

  @override
  String get deleteCall => 'Delete';

  @override
  String get report => 'Report';

  @override
  String get notLoggedIn => 'Not logged in. Please log in.';

  @override
  String reportedAsLegitimate(String phoneNumber) {
    return '$phoneNumber reported as legitimate';
  }

  @override
  String reportError(String error) {
    return 'Error reporting: $error';
  }

  @override
  String get numberRejectedByServer =>
      'The number was not accepted by the server. Please check the format.';

  @override
  String reportedAsSpam(String phoneNumber) {
    return '$phoneNumber reported as SPAM';
  }

  @override
  String get selectSpamCategory => 'Select SPAM category';

  @override
  String get errorDeletingAllCalls => 'Error deleting all calls';

  @override
  String get errorDeletingCall => 'Error deleting call';

  @override
  String get notLoggedInShort => 'Not logged in';

  @override
  String get errorOpeningPhoneBlock => 'Error opening PhoneBlock.';

  @override
  String get permissionNotGranted => 'Permission was not granted.';

  @override
  String get setupTitle => 'PhoneBlock Mobile - Setup';

  @override
  String get welcome => 'Welcome';

  @override
  String get connectPhoneBlockAccount => 'Connect PhoneBlock account';

  @override
  String get permissions => 'Permissions';

  @override
  String get allowCallFiltering => 'Allow call filtering';

  @override
  String get done => 'Done';

  @override
  String get setupComplete => 'Setup complete';

  @override
  String get minReportsCount => 'Minimum number of reports';

  @override
  String callsBlockedAfterReports(int count) {
    return 'Calls will be blocked after $count reports';
  }

  @override
  String rangesBlockedAfterReports(int count) {
    return 'Ranges will be blocked after $count reports';
  }

  @override
  String get welcomeMessage =>
      'Welcome to PhoneBlock Mobile!\n\nThis app helps you automatically block spam calls. To use it, you need a free account at PhoneBlock.net.\n\nConnect your PhoneBlock account to continue:';

  @override
  String get connectToPhoneBlock => 'Connect to PhoneBlock';

  @override
  String get connectedToPhoneBlock => 'Connected to PhoneBlock';

  @override
  String get accountConnectedSuccessfully => '✓ Account successfully connected';

  @override
  String get permissionsMessage =>
      'To automatically block spam calls, PhoneBlock Mobile needs permission to screen incoming calls.\n\nThis permission is required for the app to work:';

  @override
  String get permissionGranted => 'Permission granted';

  @override
  String get permissionGrantedSuccessfully =>
      '✓ Permission successfully granted';

  @override
  String get setupCompleteMessage =>
      'Setup complete!\n\nPhoneBlock Mobile is now ready to block spam calls. The app automatically checks incoming calls and blocks known spam numbers based on the PhoneBlock database.\n\nPress \"Done\" to go to the main screen.';

  @override
  String get verifyingLoginTitle => 'Verifying Login';

  @override
  String get loginSuccessMessage => 'Login successful!';

  @override
  String get redirectingToSetup => 'Redirecting to setup...';

  @override
  String tokenVerificationFailed(String error) {
    return 'Token verification failed: $error';
  }

  @override
  String get backToSetup => 'Back to setup';

  @override
  String get tokenBeingVerified => 'Token is being verified...';

  @override
  String get failedToOpenPhoneBlock => 'Failed to open PhoneBlock.';

  @override
  String get ratingLegitimate => 'Legitimate';

  @override
  String get ratingAdvertising => 'Advertising';

  @override
  String get ratingSpam => 'SPAM';

  @override
  String get ratingPingCall => 'Ping call';

  @override
  String get ratingGamble => 'Prize draw';

  @override
  String get ratingFraud => 'Fraud';

  @override
  String get ratingPoll => 'Survey';

  @override
  String get noLoginTokenReceived => 'No login token received.';

  @override
  String get settingSaved => 'Setting saved';

  @override
  String get errorSaving => 'Error saving';

  @override
  String ratePhoneNumber(String phoneNumber) {
    return 'Rate $phoneNumber';
  }

  @override
  String reportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count complaints',
      one: '1 Complaint',
    );
    return '$_temp0';
  }

  @override
  String rangeReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Complaints in the number range',
      one: '1 Complaint in the number range',
    );
    return '$_temp0';
  }

  @override
  String legitimateReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count legitimate reports',
      one: '1 legitimate report',
    );
    return '$_temp0';
  }

  @override
  String get noReports => 'No reports';

  @override
  String todayTime(String time) {
    return 'Today, $time';
  }

  @override
  String yesterdayTime(String time) {
    return 'Yesterday, $time';
  }

  @override
  String get callHistoryRetention => 'Call History Retention';

  @override
  String retentionPeriodDescription(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: 'Keep calls for $days days',
      one: 'Keep calls for 1 day',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfinite => 'Keep all calls';

  @override
  String retentionDays(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: '$days days',
      one: '1 day',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfiniteOption => 'Infinite';

  @override
  String get addCommentSpam => 'Add Comment (Optional)';

  @override
  String get commentHintSpam =>
      'Why is this spam? What was the call about? Please be respectful.';

  @override
  String get addCommentLegitimate => 'Add Comment (Optional)';

  @override
  String get commentHintLegitimate =>
      'Why is this legitimate? Who called you? Please be respectful.';

  @override
  String get serverSettings => 'Server Settings';

  @override
  String get serverSettingsDescription =>
      'Manage your PhoneBlock account settings';

  @override
  String get searchNumber => 'Search Number';

  @override
  String get searchPhoneNumber => 'Search Phone Number';

  @override
  String get enterPhoneNumber => 'Enter phone number';

  @override
  String get phoneNumberHint => 'e.g. +49 123 456789';

  @override
  String get search => 'Search';

  @override
  String get invalidPhoneNumber => 'Please enter a valid phone number';

  @override
  String get blacklistTitle => 'Blacklist';

  @override
  String get blacklistDescription => 'Numbers you have blocked';

  @override
  String get whitelistTitle => 'Whitelist';

  @override
  String get whitelistDescription => 'Numbers you have marked as legitimate';

  @override
  String get blacklistEmpty => 'Your blacklist is empty';

  @override
  String get whitelistEmpty => 'Your whitelist is empty';

  @override
  String get blacklistEmptyHelp =>
      'Add numbers by reporting unwanted calls as spam.';

  @override
  String get whitelistEmptyHelp =>
      'Add numbers by reporting blocked calls as legitimate.';

  @override
  String get errorLoadingList => 'Error loading list';

  @override
  String get numberRemovedFromList => 'Number removed';

  @override
  String get errorRemovingNumber => 'Error removing number';

  @override
  String get confirmRemoval => 'Confirm Removal';

  @override
  String confirmRemoveFromBlacklist(Object phone) {
    return 'Remove $phone from blacklist?';
  }

  @override
  String confirmRemoveFromWhitelist(Object phone) {
    return 'Remove $phone from whitelist?';
  }

  @override
  String get remove => 'Remove';

  @override
  String get retry => 'Retry';

  @override
  String get editComment => 'Edit Comment';

  @override
  String get commentLabel => 'Comment';

  @override
  String get commentHint => 'Add a note about this number';

  @override
  String get save => 'Save';

  @override
  String get commentUpdated => 'Comment updated';

  @override
  String get errorUpdatingComment => 'Error updating comment';

  @override
  String get notificationsTitle => 'Notifications';

  @override
  String get notificationsDescription =>
      'Show notifications about filtered calls';

  @override
  String get appearance => 'Appearance';

  @override
  String get themeMode => 'Design';

  @override
  String get themeModeDescription => 'Choose light or dark design';

  @override
  String get themeModeSystem => 'System standard';

  @override
  String get themeModeLight => 'Light';

  @override
  String get themeModeDark => 'Dark';

  @override
  String get experimentalFeatures => 'Experimental functions';

  @override
  String get answerbotFeature => 'Answering machine (Answerbot)';

  @override
  String get answerbotFeatureDescription =>
      'Experimental: Manage SPAM answering machine for the Fritz!Box in the app';

  @override
  String get answerbotMenuTitle => 'Answering machine';

  @override
  String get answerbotMenuDescription => 'Manage SPAM answering machine';

  @override
  String potentialSpamLabel(String rating) {
    return 'Suspicious: $rating';
  }

  @override
  String get statistics => 'Statistics';

  @override
  String get blockedCallsCount => 'Blocked calls';

  @override
  String get suspiciousCallsCount => 'Suspicious calls';

  @override
  String get fritzboxTitle => 'Fritz!Box';

  @override
  String get fritzboxConnected => 'Connected and protected';

  @override
  String get fritzboxConnectedPlain => 'Connected';

  @override
  String get fritzboxOffline => 'Not available';

  @override
  String get fritzboxError => 'Connection error';

  @override
  String get fritzboxNotConfiguredShort => 'Not set up';

  @override
  String get fritzboxNotConfigured => 'No Fritz!Box set up';

  @override
  String get fritzboxNotConfiguredDescription =>
      'Connect your Fritz!Box to see calls from your landline.';

  @override
  String get fritzboxConnect => 'Connect Fritz!Box';

  @override
  String get fritzboxDisconnect => 'Disconnect Fritz!Box';

  @override
  String get fritzboxDisconnectTitle => 'Disconnect Fritz! box?';

  @override
  String get fritzboxDisconnectMessage =>
      'The saved calls and access data are deleted.';

  @override
  String get fritzboxSyncNow => 'Synchronize now';

  @override
  String get fritzboxSyncDescription =>
      'Retrieving the call list from the Fritz!';

  @override
  String get fritzboxLogKnownCallers => 'Log known callers';

  @override
  String get fritzboxLogKnownCallersDescription =>
      'Also display calls from numbers in the Fritz!Box phonebook in the call list';

  @override
  String get fritzboxCallFilter => 'Filter call list';

  @override
  String get fritzboxCallFilterAll => 'All calls';

  @override
  String get fritzboxCallFilterTo => 'Calls to';

  @override
  String get fritzboxCallFilterBy => 'Answered by';

  @override
  String get fritzboxCallFilterMobile => 'Cell phone';

  @override
  String get fritzboxCallFilterMissed => 'Missed';

  @override
  String get fritzboxCallFilterHint =>
      'If no options are selected in a group, all calls are displayed.';

  @override
  String get fritzboxCallFilterGone => 'No longer available on the Fritz!Box';

  @override
  String get fritzboxCallFilterRefused =>
      'The Fritz!Box has rejected the request to display the phone numbers and devices.';

  @override
  String get fritzboxCallFilterFailed =>
      'Phone numbers and devices associated with the Fritz!Box could not be retrieved.';

  @override
  String get fritzboxCallFilterFallback =>
      'The entries from previous calls are displayed.';

  @override
  String get callListFiltered => 'Filtered';

  @override
  String get callListChangeFilter => 'Change filter';

  @override
  String get callListNoMatchingCalls => 'No calls for this filter.';

  @override
  String fritzboxSyncComplete(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count new calls synchronized',
      one: '1 new call synchronized',
      zero: 'No new calls',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxSyncError => 'Error during synchronization';

  @override
  String get fritzboxVersion => 'FRITZ!OS version';

  @override
  String get fritzboxHost => 'Address';

  @override
  String get fritzboxCachedCalls => 'Saved calls';

  @override
  String get fritzboxLastSync => 'Last synchronization';

  @override
  String get fritzboxJustNow => 'Just now';

  @override
  String fritzboxMinutesAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Before $count minutes',
      one: '1 minute ago',
    );
    return '$_temp0';
  }

  @override
  String fritzboxHoursAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count hours ago',
      one: '1 hour ago',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxWizardTitle => 'Connect Fritz!Box';

  @override
  String get fritzboxStepDetection => 'Find Fritz!Box';

  @override
  String get fritzboxStepDetectionSubtitle => 'Automatic search in the network';

  @override
  String get fritzboxStepLogin => 'Log in';

  @override
  String get fritzboxStepLoginSubtitle => 'Enter access data';

  @override
  String get fritzboxSearching => 'Search for Fritz!Box...';

  @override
  String get fritzboxNotFound => 'Fritz!Box not found';

  @override
  String get fritzboxNotFoundDescription =>
      'The Fritz!Box could not be found automatically. Please enter the address manually.';

  @override
  String get fritzboxHostLabel => 'Fritz!Box address';

  @override
  String get fritzboxRetrySearch => 'Search again';

  @override
  String get fritzboxManualConnect => 'Connect';

  @override
  String get fritzboxEnterAddressManually => 'Enter address manually';

  @override
  String get fritzboxInvalidAddress =>
      'Invalid address. Please enter an IP address or a hostname.';

  @override
  String get fritzboxChooseDevice =>
      'Multiple devices found. Please select your Fritz!Box.';

  @override
  String get localNetworkRationale =>
      'To find the Fritz!Box and communicate with it, PhoneBlock needs access to your home network.';

  @override
  String get localNetworkAllow => 'Allow access';

  @override
  String get localNetworkDenied =>
      'Access to the home network is not permitted';

  @override
  String get localNetworkOpenSettings => 'Open Settings';

  @override
  String get fritzboxLoginDescription =>
      'Enter your Fritz!Box access data. You can find them in the Fritz!Box user interface under System > Fritz!Box user.';

  @override
  String get fritzboxShowUsername => 'Enter user name';

  @override
  String get fritzboxShowUsernameHint => 'The default user is normally used';

  @override
  String get fritzboxUsernameLabel => 'User name';

  @override
  String get fritzboxPasswordLabel => 'Password';

  @override
  String get fritzboxCredentialsNote =>
      'Your access data is stored securely on your device.';

  @override
  String get fritzboxTestAndSave => 'Testing and saving';

  @override
  String get fritzboxConnectionFailed =>
      'Connection failed. Please check the access data.';

  @override
  String get fritzboxFillAllFields => 'Please fill in all fields.';

  @override
  String get fritzboxOfflineBanner =>
      'Fritz! box not reachable - show saved calls';

  @override
  String get sourceMobile => 'Mobile';

  @override
  String get sourceFritzbox => 'Fritz!Box';

  @override
  String get fritzboxStepBlocklist => 'Spam protection';

  @override
  String get fritzboxStepBlocklistSubtitle => 'Set up block list';

  @override
  String get fritzboxBlocklistDescription =>
      'Select how your Fritz!Box should be protected against spam calls.';

  @override
  String get fritzboxCardDavTitle => 'CardDAV blocklist';

  @override
  String get fritzboxCardDavDescription =>
      'Fritz!Box synchronizes the block list directly with PhoneBlock. Recommended for FRITZ!OS 7.20+.';

  @override
  String get fritzboxSkipBlocklist => 'Set up later';

  @override
  String get fritzboxSkipBlocklistDescription =>
      'You can activate spam protection later in the settings.';

  @override
  String get fritzboxVersionTooOldForCardDav =>
      'CardDAV requires FRITZ!OS 7.20 or newer. Your Fritz!Box has an older version.';

  @override
  String get fritzboxFinishSetup => 'Finalize setup';

  @override
  String get fritzboxPhoneBlockNotLoggedIn =>
      'Please log in to PhoneBlock first.';

  @override
  String get fritzboxCannotGetUsername =>
      'PhoneBlock user name could not be retrieved.';

  @override
  String get fritzboxBlocklistConfigFailed => 'Block list could not be set up.';

  @override
  String get fritzboxNeedsSettingsRight =>
      'To do this, the Fritz!Box user needs the “FRITZ!Box Settings” permission.';

  @override
  String get fritzboxCardDavStatus => 'CardDAV status';

  @override
  String get fritzboxCardDavStatusSynced => 'Synchronized';

  @override
  String get fritzboxCardDavStatusPending => 'Synchronization pending';

  @override
  String get fritzboxCardDavStatusError => 'Synchronization error';

  @override
  String get fritzboxCardDavStatusDisabled => 'Deactivated';

  @override
  String get fritzboxCardDavNote =>
      'The Fritz!Box synchronizes the phone book once a day at midnight.';

  @override
  String get fritzboxBlocklistMode => 'Spam protection mode';

  @override
  String get fritzboxBlocklistModeCardDav =>
      'CardDAV (automatic synchronization)';

  @override
  String get fritzboxBlocklistModeNone => 'Not activated';

  @override
  String get fritzboxEnableCardDav => 'Activate CardDAV';

  @override
  String get fritzboxEnableCardDavDescription =>
      'Synchronize spam blocklist directly with Fritz!Box';

  @override
  String get fritzboxCardDavEnabled => 'CardDAV blocklist activated';

  @override
  String get fritzboxDisableCardDav => 'Remove block list';

  @override
  String get fritzboxDisableCardDavTitle => 'Remove blocklist?';

  @override
  String get fritzboxDisableCardDavMessage =>
      'The block list is removed from the Fritz!';

  @override
  String get fritzboxDisable => 'Remove';

  @override
  String get fritzboxCardDavDisabled => 'Blocklist removed';

  @override
  String get fritzboxAnswerbotTitle => 'Answering machine';

  @override
  String get fritzboxAnswerbotActive => 'Answering machine active';

  @override
  String get fritzboxAnswerbotPaused => 'Answering machine paused';

  @override
  String get fritzboxAnswerbotNotRegistered =>
      'Answering machine not connected';

  @override
  String get fritzboxAnswerbotEnabling => 'Activate answering machine...';

  @override
  String get fritzboxAnswerbotDescription =>
      'SPAM calls are automatically answered by the PhoneBlock answering machine.';

  @override
  String get fritzboxEnableAnswerbot => 'Activate answering machine';

  @override
  String get fritzboxEnableAnswerbotDescription =>
      'Have SPAM calls automatically answered by the PhoneBlock answering machine';

  @override
  String get fritzboxDisableAnswerbot => 'Remove answering machine';

  @override
  String get fritzboxDisableAnswerbotTitle => 'Remove answering machine?';

  @override
  String get fritzboxDisableAnswerbotMessage =>
      'The PhoneBlock answering machine is removed from the Fritz!Box and deactivated on the server.';

  @override
  String get fritzboxAnswerbotEnabled => 'Answering machine activated';

  @override
  String get fritzboxAnswerbotDisabled => 'Answering machine deactivated';

  @override
  String get fritzboxAnswerbotSetupFailed =>
      'Answering machine could not be set up.';

  @override
  String get fritzboxAnswerbotStepCreating => 'Create answering machine...';

  @override
  String get fritzboxAnswerbotStepDetecting => 'Check external access...';

  @override
  String get fritzboxAnswerbotStepDynDns => 'Configure DynDNS...';

  @override
  String get fritzboxAnswerbotStepWaitingDynDns =>
      'Waiting for DynDNS registration...';

  @override
  String get fritzboxAnswerbotStepSip => 'Register SIP device...';

  @override
  String get fritzboxAnswerbotStepInternetAccess =>
      'Activate Internet access...';

  @override
  String get fritzboxAnswerbotStepEnabling => 'Activate answering machine...';

  @override
  String get fritzboxAnswerbotStepWaiting => 'Waiting for registration...';

  @override
  String get fritzboxAnswerbotSetupTitle => 'Setting up an answering machine';

  @override
  String get fritzboxAnswerbotSetupSuccess =>
      'The answering machine has been set up successfully and is now active.';

  @override
  String fritzboxAnswerbotSetupErrorDetail(String error) {
    return 'Error: $error';
  }

  @override
  String get fritzboxAnswerbotStepSecondFactor =>
      'Please confirm access on your Fritz!Box...';

  @override
  String get fritzboxSecondFactorButton => 'Press any button on the Fritz!Box';

  @override
  String fritzboxSecondFactorDtmf(String code) {
    return 'Or dial $code on a connected telephone';
  }

  @override
  String get fritzboxAnswerbotSettings => 'Answerbot settings';

  @override
  String get wildcardRulesHeader => 'Wildcard rules';

  @override
  String get blockedNumbersHeader => 'Blocked numbers';

  @override
  String get addNumber => 'Add number';

  @override
  String get phoneNumberLabel => 'Phone number';

  @override
  String get wildcardToggle => 'Block number range';

  @override
  String get wildcardOnlyBlacklist =>
      'Wildcards (*) are only allowed in the block list.';

  @override
  String get wildcardHint => 'Blocks all numbers beginning with this prefix';

  @override
  String get wildcardTooShort =>
      'Prefix must contain at least one country code (e.g. +43)';

  @override
  String get wildcardInvalidFormat =>
      'Invalid number format. Please use international prefix (e.g. +43 or 0043).';

  @override
  String get wildcardDuplicate => 'This number range is already blocked.';

  @override
  String get wildcardAdded => 'Number range locked';

  @override
  String get wildcardRemoved => 'Wildcard rule removed';

  @override
  String get wildcardAddFailed =>
      'Unable to block the number range: PhoneBlock is unavailable. Please try again later.';

  @override
  String get wildcardRemoveFailed =>
      'Could not remove the wildcard rule: PhoneBlock is unavailable. Please try again later.';

  @override
  String confirmRemoveWildcard(String prefix) {
    return 'Really remove wildcard rule $prefix*?';
  }

  @override
  String get numberAdded => 'Number added to the blacklist';

  @override
  String get addCommentWildcard => 'Add comment (optional)';

  @override
  String get commentHintWildcard => 'Why are you blocking this number range?';

  @override
  String get next => 'Next';

  @override
  String get add => 'Add';

  @override
  String get onPersonalBlocklist => 'On your block list';

  @override
  String get wildcardBlocked => 'Wildcard rule';

  @override
  String matchedWildcardFilter(String prefix) {
    return 'Filter: $prefix';
  }

  @override
  String get blocklistCache => 'Blocklist cache';

  @override
  String blocklistCachedEntries(int count) {
    return '$count numbers';
  }

  @override
  String blocklistLastSync(String time) {
    return 'Last synchronization';
  }

  @override
  String get blocklistLastSyncNever => 'Never';

  @override
  String blocklistLastSyncAgoDays(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Days',
      one: 'Day',
    );
    return 'before $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoHours(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Hours',
      one: 'Hour',
    );
    return 'before $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoMinutes(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'minutes',
      one: 'minute',
    );
    return 'before $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoSeconds(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Seconds',
      one: 'Second',
    );
    return 'before $count $_temp0';
  }

  @override
  String get blocklistVersion => 'Version';

  @override
  String get blocklistSyncNow => 'Synchronize now';

  @override
  String get blocklistSyncing => 'Synchronize...';

  @override
  String get blocklistSyncSuccess => 'Blocklist synchronization successful';

  @override
  String get blocklistSyncFailed => 'Blocklist synchronization failed';

  @override
  String personalizedAddedDate(String date) {
    return 'Added: $date';
  }

  @override
  String get countryFilterTitle => 'Block calls from abroad';

  @override
  String get countryFilterDescription =>
      'Only calls from the allowed countries will go through.';

  @override
  String get countryFilterOff => 'Off';

  @override
  String get allowedCountries => 'Allowed Countries';

  @override
  String get addCountry => 'Add Country';

  @override
  String get searchCountry => 'Search for a country or area code';

  @override
  String countrySharedCallingCode(String countries) {
    return 'Also applies to $countries';
  }

  @override
  String get countryFilterKeepOne =>
      'At least one country must remain allowed.';

  @override
  String get countryFilterBlocked => 'Country filter';

  @override
  String get blockHiddenNumbers => 'Block calls with a withheld number';

  @override
  String get blockHiddenNumbersDescription =>
      'Calls with a withheld number are rejected.';

  @override
  String get hiddenNumber => 'Withheld number';

  @override
  String get hiddenNumberBlocked => 'Anonymous';

  @override
  String get addContact => 'Create contact';

  @override
  String get addContactTitle => 'Add a contact to the Fritz!Box';

  @override
  String get addContactName => 'Name';

  @override
  String get addContactNameRequired => 'Please enter a name.';

  @override
  String get addContactNumberType => 'Type of number';

  @override
  String get numberTypeHome => 'Private';

  @override
  String get numberTypeMobile => 'Cell phone';

  @override
  String get numberTypeWork => 'Business';

  @override
  String get numberTypeFaxHome => 'Private fax';

  @override
  String get numberTypeFaxWork => 'Business fax';

  @override
  String get addContactVip => 'Important Person (VIP)';

  @override
  String get addContactPhonebook => 'Phone Book';

  @override
  String get addContactChangePhonebook => 'Change';

  @override
  String phonebookReadOnly(String name) {
    return '$name (synchronized, read-only)';
  }

  @override
  String get addContactPickPhonebook =>
      'Please select the phonebook where the contact will be added.';

  @override
  String get addContactNotWritable =>
      'This phonebook is synchronized and write-protected. Please select another one.';

  @override
  String get addContactPhonebookMoved =>
      'The saved phonebook no longer exists. Please dial again.';

  @override
  String get addContactNoWritablePhonebook =>
      'The Fritz!Box does not have a phonebook where contacts can be added.';

  @override
  String get addContactPhonebooksUnreadable =>
      'The Fritz!Box phonebooks could not be read. Please try again later.';

  @override
  String addContactError(String error) {
    return 'Could not create contact: $error';
  }

  @override
  String contactAdded(String name) {
    return '$name has been added to the Fritz!Box phone book.';
  }

  @override
  String get fritzboxNotReachableForContact =>
      'Fritz!Box is unreachable. Contacts for Fritz!Box calls can only be created within the home network.';

  @override
  String get noContactsApp =>
      'No Contacts app was found that can be used to create the contact.';
}
