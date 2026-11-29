// ignore: unused_import
import 'package:intl/intl.dart' as intl;
import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for French (`fr`).
class AppLocalizationsFr extends AppLocalizations {
  AppLocalizationsFr([String locale = 'fr']) : super(locale);

  @override
  String get mailboxForwardingTitle => 'Boîte vocale en cas d\'appels bloqués';

  @override
  String get mailboxForwardingSubtitle =>
      'Vérifier ou modifier le transfert en cas de ligne occupée';

  @override
  String get mailboxForwardingExplanation =>
      'PhoneBlock rejette les appels provenant de numéros bloqués. Votre opérateur mobile signale alors à l\'appelant que la ligne est occupée et peut transférer l\'appel vers votre boîte vocale.';

  @override
  String get mailboxForwardingTradeoff =>
      'Si vous désactivez uniquement le renvoi d\'appel en cas de ligne occupée, les renvois en cas de non-réponse et d\'indisponibilité restent inchangés. Même les appelants dont vous refusez vous-même l\'appel entendront alors la tonalité « occupé » et ne pourront pas accéder à la messagerie vocale.';

  @override
  String get mailboxForwardingReminder =>
      'Avant de désactiver le transfert, vérifiez l\'état et notez le numéro de boîte vocale affiché. Vous pouvez l\'enregistrer ci-dessous pour le réactiver ultérieurement. Les boutons ouvrent l\'application Téléphone avec le code correspondant ; appuyez sur « Appeler » dans cette application.';

  @override
  String get mailboxCheckStatus => 'Vérifier l\'état';

  @override
  String get mailboxDisableBusy =>
      'Désactiver la boîte vocale lorsque la ligne est occupée';

  @override
  String get mailboxEnableBusy => 'Réactiver (annuler)';

  @override
  String get mailboxFallbackTitle =>
      'Si le transfert ne peut pas être réactivé';

  @override
  String get mailboxNumberHint =>
      'Numéro de boîte aux lettres issu de « Vérifier le statut »';

  @override
  String get mailboxNumberInvalid =>
      'Saisissez uniquement des chiffres et, éventuellement, un signe « + » en début de numéro.';

  @override
  String get mailboxEnableWithNumber =>
      'Activer avec le numéro de boîte vocale';

  @override
  String get mailboxCarrierHint =>
      'Ces codes fonctionnent sur la plupart des réseaux GSM et LTE. Certains opérateurs utilisent d\'autres codes. Le cas échéant, renseignez-vous auprès de votre opérateur.';

  @override
  String get mailboxSmsHint =>
      'De nombreux opérateurs permettent également de désactiver les SMS de notification d\'appels manqués sans message dans les paramètres de la messagerie vocale.';

  @override
  String get mailboxFaq => 'Plus d\'informations sur PhoneBlock';

  @override
  String get mailboxDialerError =>
      'L\'application Téléphone n\'a pas pu être ouverte.';

  @override
  String get mailboxLinkError => 'Impossible d\'ouvrir la page Web.';

  @override
  String get mailboxStorageError =>
      'Le numéro de boîte aux lettres n\'a pas pu être enregistré ou chargé.';

  @override
  String get appTitle => 'PhoneBlock Mobile';

  @override
  String get settings => 'Réglages';

  @override
  String get deleteAll => 'Supprimer tout';

  @override
  String get noCallsYet => 'Pas encore d\'appels filtrés';

  @override
  String get noCallsDescription =>
      'PhoneBlock vérifiera automatiquement les appels entrants et bloquera les appels SPAM.';

  @override
  String get blocked => 'Bloque';

  @override
  String get accepted => 'Adopté';

  @override
  String get notBlocked => 'Non bloqué';

  @override
  String get missed => 'Manqué';

  @override
  String votes(int count) {
    return '$count votes';
  }

  @override
  String get viewOnPhoneBlock => 'Afficher sur PhoneBlock';

  @override
  String get confirmDeleteAll => 'Supprimer tous les appels filtrés ?';

  @override
  String get confirmDeleteAllMessage =>
      'Cette action ne peut pas être annulée.';

  @override
  String get cancel => 'Annuler';

  @override
  String get delete => 'Supprimer';

  @override
  String get settingsTitle => 'Réglages';

  @override
  String get callScreening => 'Filtrage des appels';

  @override
  String get minSpamReports => 'Messages SPAM minimaux';

  @override
  String minSpamReportsDescription(int count) {
    return 'Les numéros sont bloqués à partir de $count messages';
  }

  @override
  String get blockNumberRanges => 'Bloquer des plages de numéros';

  @override
  String get blockNumberRangesDescription =>
      'Bloquer les domaines avec beaucoup de messages SPAM';

  @override
  String get minSpamReportsInRange => 'Messages SPAM minimaux dans le domaine';

  @override
  String minSpamReportsInRangeDescription(int count) {
    return 'Les domaines sont bloqués à partir de $count messages';
  }

  @override
  String get about => 'Sur';

  @override
  String get version => 'Version';

  @override
  String get developer => 'Développeur';

  @override
  String get developerName => 'Bernhard Haumacher';

  @override
  String get diagnosticLog => 'Protocole de diagnostic';

  @override
  String get diagnosticLogShare => 'Partager';

  @override
  String get diagnosticLogClear => 'Supprimer';

  @override
  String get diagnosticLogRefresh => 'Actualiser';

  @override
  String get diagnosticLogEmpty => 'Le journal est vide.';

  @override
  String get diagnosticLogReadError =>
      '(fichier journal actuellement illisible)';

  @override
  String get diagnosticLogClearConfirmTitle => 'Supprimer le journal ?';

  @override
  String get diagnosticLogClearConfirmBody =>
      'Toutes les entrées du journal de diagnostic sont supprimées.';

  @override
  String get diagnosticLogShareSubject => 'Protocole de diagnostic PhoneBlock';

  @override
  String get website => 'Site web';

  @override
  String get websiteUrl => 'phoneblock.net';

  @override
  String get sourceCode => 'Code source';

  @override
  String get sourceCodeLicense => 'Open Source (GPL-3.0)';

  @override
  String get reportProblem => 'Signaler un problème';

  @override
  String get reportProblemSubtitle => 'Problèmes GitHub';

  @override
  String get aboutDescription =>
      'PhoneBlock est un projet open-source sans traçage et sans publicité. Le service est financé par des dons.';

  @override
  String get donate => 'Dons';

  @override
  String pendingCallsNotification(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count nouveaux appels filtrés',
      one: '1 nouvel appel filtré',
    );
    return '$_temp0';
  }

  @override
  String get tapToOpen => 'Tapez pour ouvrir l\'application';

  @override
  String get setupWelcome => 'Bienvenue sur PhoneBlock Mobile';

  @override
  String get setupPermissionsRequired => 'Autorisations requises';

  @override
  String get grantPermission => 'Donner l\'autorisation';

  @override
  String get continue_ => 'Continuer';

  @override
  String get finish => 'Prêt';

  @override
  String get loginRequired => 'Inscription PhoneBlock';

  @override
  String get loginToPhoneBlock => 'S\'inscrire sur PhoneBlock';

  @override
  String get verifyingLogin => 'Inscription en cours de vérification...';

  @override
  String get loginFailed => 'Échec de la connexion';

  @override
  String get loginSuccess => 'Inscription réussie !';

  @override
  String get reportAsLegitimate => 'Signaler comme légitime';

  @override
  String get reportAsSpam => 'Signaler comme SPAM';

  @override
  String get viewOnPhoneBlockMenu => 'Voir sur PhoneBlock';

  @override
  String get copyNumber => 'Copier le numéro';

  @override
  String get numberCopied => 'Numéro copié dans le presse-papiers';

  @override
  String get deleteCall => 'Supprimer';

  @override
  String get report => 'Signaler';

  @override
  String get notLoggedIn =>
      'Vous n\'êtes pas inscrit. Veuillez vous connecter.';

  @override
  String reportedAsLegitimate(String phoneNumber) {
    return '$phoneNumber déclaré comme légitime';
  }

  @override
  String reportError(String error) {
    return 'Erreur lors de la déclaration : $error';
  }

  @override
  String get numberRejectedByServer =>
      'Le numéro n\'a pas été accepté par le serveur. Veuillez vérifier son format.';

  @override
  String reportedAsSpam(String phoneNumber) {
    return '$phoneNumber signalé comme SPAM';
  }

  @override
  String get selectSpamCategory => 'Choisir la catégorie de SPAM';

  @override
  String get errorDeletingAllCalls =>
      'Erreur lors de la suppression de tous les appels';

  @override
  String get errorDeletingCall => 'Erreur lors de l\'effacement de l\'appel';

  @override
  String get notLoggedInShort => 'Non inscrit';

  @override
  String get errorOpeningPhoneBlock =>
      'Erreur lors de l\'ouverture de PhoneBlock.';

  @override
  String get permissionNotGranted => 'L\'autorisation n\'a pas été accordée.';

  @override
  String get setupTitle => 'PhoneBlock Mobile - Configuration';

  @override
  String get welcome => 'Bienvenue sur';

  @override
  String get connectPhoneBlockAccount => 'Connecter un compte PhoneBlock';

  @override
  String get permissions => 'Autorisations';

  @override
  String get allowCallFiltering => 'Autoriser le filtrage des appels';

  @override
  String get done => 'Prêt';

  @override
  String get setupComplete => 'Mise en place terminée';

  @override
  String get minReportsCount => 'Nombre minimal de messages';

  @override
  String callsBlockedAfterReports(int count) {
    return 'Les appels sont bloqués à partir des messages $count.';
  }

  @override
  String rangesBlockedAfterReports(int count) {
    return 'Les domaines sont bloqués à partir de $count messages';
  }

  @override
  String get welcomeMessage =>
      'Bienvenue sur PhoneBlock Mobile !\n\nCette application vous aide à bloquer automatiquement les appels de spam. Pour cela, vous avez besoin d\'un compte gratuit sur PhoneBlock.net.\n\nConnectez-vous à votre compte PhoneBlock pour continuer :';

  @override
  String get connectToPhoneBlock => 'Se connecter à PhoneBlock';

  @override
  String get connectedToPhoneBlock => 'Connecté à PhoneBlock';

  @override
  String get accountConnectedSuccessfully => '✓ Compte connecté avec succès';

  @override
  String get permissionsMessage =>
      'Pour bloquer automatiquement les appels spam, PhoneBlock Mobile a besoin de l\'autorisation de vérifier les appels entrants.\n\nCette autorisation est nécessaire pour que l\'application fonctionne :';

  @override
  String get permissionGranted => 'Autorisation accordée';

  @override
  String get permissionGrantedSuccessfully =>
      '✓ Autorisation accordée avec succès';

  @override
  String get setupCompleteMessage =>
      'Installation terminée !\n\nPhoneBlock Mobile est maintenant prêt à bloquer les appels de spam. L\'application vérifie automatiquement les appels entrants et bloque les numéros de spam connus en se basant sur la base de données PhoneBlock.\n\nAppuyez sur \"Terminé\" pour revenir à l\'écran principal.';

  @override
  String get verifyingLoginTitle => 'Vérifier le login';

  @override
  String get loginSuccessMessage => 'Connexion réussie !';

  @override
  String get redirectingToSetup => 'Transfert vers l\'établissement...';

  @override
  String tokenVerificationFailed(String error) {
    return 'Échec de la vérification du jeton : $error';
  }

  @override
  String get backToSetup => 'Retour à l\'établissement';

  @override
  String get tokenBeingVerified => 'Token en cours de vérification...';

  @override
  String get failedToOpenPhoneBlock => 'PhoneBlock n\'a pas pu être ouvert.';

  @override
  String get ratingLegitimate => 'Légitime';

  @override
  String get ratingAdvertising => 'Publicité';

  @override
  String get ratingSpam => 'SPAM';

  @override
  String get ratingPingCall => 'Appel ping';

  @override
  String get ratingGamble => 'Jeu-concours';

  @override
  String get ratingFraud => 'Fraude';

  @override
  String get ratingPoll => 'Sondage';

  @override
  String get noLoginTokenReceived => 'Aucun jeton de connexion reçu.';

  @override
  String get settingSaved => 'Réglage enregistré';

  @override
  String get errorSaving => 'Erreur lors de la sauvegarde';

  @override
  String ratePhoneNumber(String phoneNumber) {
    return 'évaluer $phoneNumber';
  }

  @override
  String reportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Plaintes',
      one: '1 plainte',
    );
    return '$_temp0';
  }

  @override
  String rangeReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Plaintes dans le domaine numérique',
      one: '1 plainte dans la zone de numérotation',
    );
    return '$_temp0';
  }

  @override
  String legitimateReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Messages légitimes',
      one: '1 déclaration de légitimité',
    );
    return '$_temp0';
  }

  @override
  String get noReports => 'Aucun message';

  @override
  String todayTime(String time) {
    return 'Aujourd\'hui, $time';
  }

  @override
  String yesterdayTime(String time) {
    return 'Hier, $time';
  }

  @override
  String get callHistoryRetention =>
      'Enregistrement de l\'historique des appels';

  @override
  String retentionPeriodDescription(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: 'Conserver les appels $days jours',
      one: 'Conserver les appels 1 jour',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfinite => 'Conserver tous les appels';

  @override
  String retentionDays(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: '$days jours',
      one: '1 jour',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfiniteOption => 'Illimité';

  @override
  String get addCommentSpam => 'Ajouter un commentaire (facultatif)';

  @override
  String get commentHintSpam =>
      'Pourquoi est-ce du spam ? Quel était le sujet de l\'appel ? Restez courtois.';

  @override
  String get addCommentLegitimate => 'Ajouter un commentaire (facultatif)';

  @override
  String get commentHintLegitimate =>
      'Pourquoi est-ce légitime ? Qui vous a appelé ? Restez courtois.';

  @override
  String get serverSettings => 'Paramètres du serveur';

  @override
  String get serverSettingsDescription =>
      'Gérer les paramètres de votre compte PhoneBlock';

  @override
  String get searchNumber => 'Chercher un numéro';

  @override
  String get searchPhoneNumber => 'Chercher un numéro de téléphone';

  @override
  String get enterPhoneNumber => 'Saisir le numéro de téléphone';

  @override
  String get phoneNumberHint => 'par ex. +49 123 456789';

  @override
  String get search => 'Rechercher';

  @override
  String get invalidPhoneNumber =>
      'Veuillez saisir un numéro de téléphone valide';

  @override
  String get blacklistTitle => 'Liste noire';

  @override
  String get blacklistDescription => 'Numéros que vous avez bloqués';

  @override
  String get whitelistTitle => 'Liste blanche';

  @override
  String get whitelistDescription =>
      'Numéros que vous avez marqués comme légitimes';

  @override
  String get blacklistEmpty => 'Votre liste noire est vide';

  @override
  String get whitelistEmpty => 'Votre liste blanche est vide';

  @override
  String get blacklistEmptyHelp =>
      'Ajoutez des numéros en signalant les appels indésirables comme spam.';

  @override
  String get whitelistEmptyHelp =>
      'Ajoutez des numéros en signalant les appels bloqués comme légitimes.';

  @override
  String get errorLoadingList => 'Erreur lors du chargement de la liste';

  @override
  String get numberRemovedFromList => 'Numéro retiré';

  @override
  String get errorRemovingNumber => 'Erreur lors de la suppression du numéro';

  @override
  String get confirmRemoval => 'Confirmer la suppression';

  @override
  String confirmRemoveFromBlacklist(Object phone) {
    return 'Supprimer $phone de la liste noire ?';
  }

  @override
  String confirmRemoveFromWhitelist(Object phone) {
    return 'Supprimer $phone de la liste blanche ?';
  }

  @override
  String get remove => 'Supprimer';

  @override
  String get retry => 'Essayer à nouveau';

  @override
  String get editComment => 'Modifier le commentaire';

  @override
  String get commentLabel => 'Commentaire';

  @override
  String get commentHint => 'Ajouter une note à ce numéro';

  @override
  String get save => 'Enregistrer';

  @override
  String get commentUpdated => 'Commentaire mis à jour';

  @override
  String get errorUpdatingComment =>
      'Erreur lors de la mise à jour du commentaire';

  @override
  String get notificationsTitle => 'Notifications';

  @override
  String get notificationsDescription =>
      'Afficher les notifications d\'appels filtrés';

  @override
  String get appearance => 'Apparence';

  @override
  String get themeMode => 'Design';

  @override
  String get themeModeDescription => 'Choisir un design clair ou foncé';

  @override
  String get themeModeSystem => 'Système standard';

  @override
  String get themeModeLight => 'Lumineux';

  @override
  String get themeModeDark => 'Sombre';

  @override
  String get experimentalFeatures => 'Fonctions expérimentales';

  @override
  String get answerbotFeature => 'Répondeur téléphonique (Answerbot)';

  @override
  String get answerbotFeatureDescription =>
      'Expérimental : gérer le répondeur SPAM pour la Fritz!Box dans l\'application';

  @override
  String get answerbotMenuTitle => 'Répondeur téléphonique';

  @override
  String get answerbotMenuDescription => 'Gérer les répondeurs SPAM';

  @override
  String potentialSpamLabel(String rating) {
    return 'Suspect : $rating';
  }

  @override
  String get statistics => 'Statistiques';

  @override
  String get blockedCallsCount => 'Appels bloqués';

  @override
  String get suspiciousCallsCount => 'Appels suspects';

  @override
  String get fritzboxTitle => 'Fritz!Box';

  @override
  String get fritzboxConnected => 'Connectée et protégée';

  @override
  String get fritzboxConnectedPlain => 'Connecté';

  @override
  String get fritzboxOffline => 'Pas disponible';

  @override
  String get fritzboxError => 'Erreur de connexion';

  @override
  String get fritzboxNotConfiguredShort => 'Non aménagé';

  @override
  String get fritzboxNotConfigured => 'Pas de Fritz!Box configurée';

  @override
  String get fritzboxNotConfiguredDescription =>
      'Connectez-vous à votre Fritz!Box pour voir les appels de votre ligne fixe.';

  @override
  String get fritzboxConnect => 'Connecter la Fritz!Box';

  @override
  String get fritzboxDisconnect => 'Déconnecter la Fritz!Box';

  @override
  String get fritzboxDisconnectTitle => 'Déconnecter la Fritz!Box ?';

  @override
  String get fritzboxDisconnectMessage =>
      'Les appels et les données d\'accès enregistrés sont effacés.';

  @override
  String get fritzboxSyncNow => 'Synchroniser maintenant';

  @override
  String get fritzboxSyncDescription =>
      'Consulter la liste d\'appels de la Fritz!Box';

  @override
  String get fritzboxLogKnownCallers => 'Enregistrer les appelants connus';

  @override
  String get fritzboxLogKnownCallersDescription =>
      'Afficher également dans la liste des appels les appels provenant de numéros figurant dans le répertoire de la Fritz!Box';

  @override
  String get fritzboxCallFilter => 'Filtrer la liste des appels';

  @override
  String get fritzboxCallFilterAll => 'Tous les appels';

  @override
  String get fritzboxCallFilterTo => 'Appels vers';

  @override
  String get fritzboxCallFilterBy => 'Répondu par';

  @override
  String get fritzboxCallFilterMobile => 'Téléphone portable';

  @override
  String get fritzboxCallFilterMissed => 'Appel manqué';

  @override
  String get fritzboxCallFilterHint =>
      'Si aucune case n\'est cochée dans un groupe, tous les appels s\'affichent.';

  @override
  String get fritzboxCallFilterGone =>
      'N\'est plus disponible dans la Fritz!Box';

  @override
  String get fritzboxCallFilterRefused =>
      'La Fritz!Box a refusé la requête concernant les numéros de téléphone et les appareils.';

  @override
  String get fritzboxCallFilterFailed =>
      'Les numéros d\'appel et les appareils de la Fritz!Box n\'ont pas pu être interrogés.';

  @override
  String get fritzboxCallFilterFallback =>
      'Les entrées proposées proviennent des appels précédents.';

  @override
  String get callListFiltered => 'Filtré';

  @override
  String get callListChangeFilter => 'Modifier le filtre';

  @override
  String get callListNoMatchingCalls => 'Aucun appel pour ce filtre.';

  @override
  String fritzboxSyncComplete(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count nouveaux appels synchronisés',
      one: '1 nouvel appel synchronisé',
      zero: 'Pas de nouveaux appels',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxSyncError => 'Erreur de synchronisation';

  @override
  String get fritzboxVersion => 'Version du FRITZ!OS';

  @override
  String get fritzboxHost => 'Adresse';

  @override
  String get fritzboxCachedCalls => 'Appels enregistrés';

  @override
  String get fritzboxLastSync => 'Dernière synchronisation';

  @override
  String get fritzboxJustNow => 'A l\'instant';

  @override
  String fritzboxMinutesAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Avant $count minutes',
      one: 'Il y a 1 minute',
    );
    return '$_temp0';
  }

  @override
  String fritzboxHoursAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Avant $count heures',
      one: 'Il y a 1 heure',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxWizardTitle => 'Connecter la Fritz!Box';

  @override
  String get fritzboxStepDetection => 'Trouver une Fritz!Box';

  @override
  String get fritzboxStepDetectionSubtitle =>
      'Recherche automatique sur le réseau';

  @override
  String get fritzboxStepLogin => 'S\'inscrire';

  @override
  String get fritzboxStepLoginSubtitle => 'Saisir les données d\'accès';

  @override
  String get fritzboxSearching => 'Recherche de Fritz!Box...';

  @override
  String get fritzboxNotFound => 'Fritz!Box introuvable';

  @override
  String get fritzboxNotFoundDescription =>
      'La Fritz!Box n\'a pas pu être trouvée automatiquement. Veuillez saisir l\'adresse manuellement.';

  @override
  String get fritzboxHostLabel => 'Adresse de la Fritz!Box';

  @override
  String get fritzboxRetrySearch => 'Chercher à nouveau';

  @override
  String get fritzboxManualConnect => 'Relier';

  @override
  String get fritzboxEnterAddressManually => 'Saisir l\'adresse manuellement';

  @override
  String get fritzboxInvalidAddress =>
      'Adresse non valide. Veuillez saisir une adresse IP ou un nom d\'hôte.';

  @override
  String get fritzboxChooseDevice =>
      'Plusieurs appareils détectés. Veuillez sélectionner votre Fritz!Box.';

  @override
  String get localNetworkRationale =>
      'Pour détecter la Fritz!Box et communiquer avec elle, PhoneBlock a besoin d\'accéder à votre réseau domestique.';

  @override
  String get localNetworkAllow => 'Autoriser l\'accès';

  @override
  String get localNetworkDenied => 'Accès au réseau domestique non autorisé';

  @override
  String get localNetworkOpenSettings => 'Ouvrir les paramètres';

  @override
  String get fritzboxLoginDescription =>
      'Saisissez vos données d\'accès Fritz!Box. Vous les trouverez dans l\'interface utilisateur Fritz!Box sous Système > Utilisateurs Fritz!Box.';

  @override
  String get fritzboxShowUsername => 'Saisir le nom d\'utilisateur';

  @override
  String get fritzboxShowUsernameHint =>
      'Normalement, l\'utilisateur par défaut est utilisé';

  @override
  String get fritzboxUsernameLabel => 'Nom d\'utilisateur';

  @override
  String get fritzboxPasswordLabel => 'Mot de passe';

  @override
  String get fritzboxCredentialsNote =>
      'Vos données d\'accès sont stockées en toute sécurité sur votre appareil.';

  @override
  String get fritzboxTestAndSave => 'Tester et enregistrer';

  @override
  String get fritzboxConnectionFailed =>
      'Échec de la connexion. Veuillez vérifier les données d\'accès.';

  @override
  String get fritzboxFillAllFields => 'Veuillez remplir tous les champs.';

  @override
  String get fritzboxOfflineBanner =>
      'Fritz!Box injoignable - afficher les appels enregistrés';

  @override
  String get sourceMobile => 'Mobile';

  @override
  String get sourceFritzbox => 'Fritz!Box';

  @override
  String get fritzboxStepBlocklist => 'Protection contre le spam';

  @override
  String get fritzboxStepBlocklistSubtitle => 'Configurer une liste de blocage';

  @override
  String get fritzboxBlocklistDescription =>
      'Choisissez comment votre Fritz!Box doit être protégée contre les appels de spam.';

  @override
  String get fritzboxCardDavTitle => 'Liste de blocage CardDAV';

  @override
  String get fritzboxCardDavDescription =>
      'Fritz!Box synchronise la liste de blocage directement avec PhoneBlock. Recommandé pour FRITZ!OS 7.20+.';

  @override
  String get fritzboxSkipBlocklist => 'Installer plus tard';

  @override
  String get fritzboxSkipBlocklistDescription =>
      'Vous pourrez activer la protection contre le spam plus tard dans les paramètres.';

  @override
  String get fritzboxVersionTooOldForCardDav =>
      'CardDAV nécessite FRITZ ! OS 7.20 ou une version plus récente. Votre Fritz!Box a une version plus ancienne.';

  @override
  String get fritzboxFinishSetup => 'Terminer la mise en place';

  @override
  String get fritzboxPhoneBlockNotLoggedIn =>
      'Veuillez d\'abord vous connecter à PhoneBlock.';

  @override
  String get fritzboxCannotGetUsername =>
      'Le nom d\'utilisateur PhoneBlock n\'a pas pu être récupéré.';

  @override
  String get fritzboxBlocklistConfigFailed =>
      'La liste de blocage n\'a pas pu être configurée';

  @override
  String get fritzboxNeedsSettingsRight =>
      'Pour cela, l\'utilisateur de la Fritz!Box doit disposer du droit « Paramètres de la Fritz!Box ».';

  @override
  String get fritzboxCardDavStatus => 'Statut CardDAV';

  @override
  String get fritzboxCardDavStatusSynced => 'Synchronisé';

  @override
  String get fritzboxCardDavStatusPending => 'Synchronisation en attente';

  @override
  String get fritzboxCardDavStatusError => 'Erreur de synchronisation';

  @override
  String get fritzboxCardDavStatusDisabled => 'Désactivé';

  @override
  String get fritzboxCardDavNote =>
      'La Fritz!Box synchronise l\'annuaire téléphonique une fois par jour à minuit.';

  @override
  String get fritzboxBlocklistMode => 'Mode de protection contre le spam';

  @override
  String get fritzboxBlocklistModeCardDav =>
      'CardDAV (synchronisation automatique)';

  @override
  String get fritzboxBlocklistModeNone => 'Non activé';

  @override
  String get fritzboxEnableCardDav => 'Activer CardDAV';

  @override
  String get fritzboxEnableCardDavDescription =>
      'Synchroniser la liste de blocage des spams directement avec la Fritz!Box';

  @override
  String get fritzboxCardDavEnabled => 'Liste de blocage CardDAV activée';

  @override
  String get fritzboxDisableCardDav => 'Supprimer la liste de blocage';

  @override
  String get fritzboxDisableCardDavTitle => 'Supprimer la liste de blocage ?';

  @override
  String get fritzboxDisableCardDavMessage =>
      'La liste de blocage est supprimée de la Fritz!Box.';

  @override
  String get fritzboxDisable => 'Supprimer';

  @override
  String get fritzboxCardDavDisabled => 'Liste des blocs supprimée';

  @override
  String get fritzboxAnswerbotTitle => 'Répondeur téléphonique';

  @override
  String get fritzboxAnswerbotActive => 'Répondeur actif';

  @override
  String get fritzboxAnswerbotPaused => 'Répondeur en pause';

  @override
  String get fritzboxAnswerbotNotRegistered => 'Répondeur non connecté';

  @override
  String get fritzboxAnswerbotEnabling => 'Activer le répondeur...';

  @override
  String get fritzboxAnswerbotDescription =>
      'Les appels SPAM sont automatiquement traités par le répondeur PhoneBlock.';

  @override
  String get fritzboxEnableAnswerbot => 'Activer le répondeur';

  @override
  String get fritzboxEnableAnswerbotDescription =>
      'Répondre automatiquement aux appels SPAM par la messagerie PhoneBlock';

  @override
  String get fritzboxDisableAnswerbot => 'Supprimer le répondeur';

  @override
  String get fritzboxDisableAnswerbotTitle => 'Supprimer le répondeur ?';

  @override
  String get fritzboxDisableAnswerbotMessage =>
      'La messagerie PhoneBlock est supprimée de la Fritz!Box et désactivée sur le serveur.';

  @override
  String get fritzboxAnswerbotEnabled => 'Répondeur activé';

  @override
  String get fritzboxAnswerbotDisabled => 'Répondeur désactivé';

  @override
  String get fritzboxAnswerbotSetupFailed =>
      'Le répondeur n\'a pas pu être configuré.';

  @override
  String get fritzboxAnswerbotStepCreating => 'Créer un répondeur...';

  @override
  String get fritzboxAnswerbotStepDetecting => 'Vérifier l\'accès externe...';

  @override
  String get fritzboxAnswerbotStepDynDns => 'Configurer DynDNS...';

  @override
  String get fritzboxAnswerbotStepWaitingDynDns =>
      'En attente d\'enregistrement DynDNS...';

  @override
  String get fritzboxAnswerbotStepSip => 'Enregistrer un appareil SIP...';

  @override
  String get fritzboxAnswerbotStepInternetAccess =>
      'Activer l\'accès à Internet...';

  @override
  String get fritzboxAnswerbotStepEnabling => 'Activer le répondeur...';

  @override
  String get fritzboxAnswerbotStepWaiting => 'En attente d\'enregistrement...';

  @override
  String get fritzboxAnswerbotSetupTitle =>
      'Configurer un répondeur téléphonique';

  @override
  String get fritzboxAnswerbotSetupSuccess =>
      'Le répondeur a été configuré avec succès et est maintenant actif.';

  @override
  String fritzboxAnswerbotSetupErrorDetail(String error) {
    return 'Erreur : $error';
  }

  @override
  String get fritzboxAnswerbotStepSecondFactor =>
      'Veuillez confirmer l\'accès sur votre Fritz!Box...';

  @override
  String get fritzboxSecondFactorButton =>
      'Appuyez sur n\'importe quelle touche de la Fritz!Box';

  @override
  String fritzboxSecondFactorDtmf(String code) {
    return 'Ou sélectionnez $code sur un téléphone connecté';
  }

  @override
  String get fritzboxAnswerbotSettings => 'Paramètres d\'Answerbot';

  @override
  String get wildcardRulesHeader => 'Règles des wildcards';

  @override
  String get blockedNumbersHeader => 'Numéros bloqués';

  @override
  String get addNumber => 'Ajouter un numéro';

  @override
  String get phoneNumberLabel => 'Numéro de téléphone';

  @override
  String get wildcardToggle => 'Bloquer une plage de numéros';

  @override
  String get wildcardOnlyBlacklist =>
      'Les caractères génériques (*) ne sont autorisés que dans la liste noire.';

  @override
  String get wildcardHint =>
      'Bloque tous les numéros commençant par ce préfixe';

  @override
  String get wildcardTooShort =>
      'Le préfixe doit contenir au moins un indicatif de pays (par ex. +43)';

  @override
  String get wildcardInvalidFormat =>
      'Format de numéro non valide. Veuillez utiliser l\'indicatif international (par ex. +43 ou 0043).';

  @override
  String get wildcardDuplicate => 'Cette plage de numéros est déjà bloquée.';

  @override
  String get wildcardAdded => 'Plage de numéros bloquée';

  @override
  String get wildcardRemoved => 'Règle des wildcards supprimée';

  @override
  String get wildcardAddFailed =>
      'Impossible de bloquer la plage de numéros : PhoneBlock inaccessible. Veuillez réessayer plus tard.';

  @override
  String get wildcardRemoveFailed =>
      'Impossible de supprimer la règle générique : PhoneBlock inaccessible. Veuillez réessayer plus tard.';

  @override
  String confirmRemoveWildcard(String prefix) {
    return 'Supprimer vraiment la règle joker $prefix* ?';
  }

  @override
  String get numberAdded => 'Numéro ajouté à la liste noire';

  @override
  String get addCommentWildcard => 'Ajouter un commentaire (facultatif)';

  @override
  String get commentHintWildcard =>
      'Pourquoi bloquer cette tranche de numéros ?';

  @override
  String get next => 'Continuer';

  @override
  String get add => 'Ajouter';

  @override
  String get onPersonalBlocklist => 'Sur ta liste de blocage';

  @override
  String get wildcardBlocked => 'Règle des wildcards';

  @override
  String matchedWildcardFilter(String prefix) {
    return 'Filtre : $prefix';
  }

  @override
  String get blocklistCache => 'Cache de la liste des blocs';

  @override
  String blocklistCachedEntries(int count) {
    return '$count numéros';
  }

  @override
  String blocklistLastSync(String time) {
    return 'Dernière synchronisation';
  }

  @override
  String get blocklistLastSyncNever => 'Jamais';

  @override
  String blocklistLastSyncAgoDays(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'jours',
      one: 'Jour',
    );
    return 'devant $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoHours(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'Heures',
      one: 'Heure',
    );
    return 'devant $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoMinutes(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'minutes',
      one: 'minute',
    );
    return 'devant $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoSeconds(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'secondes',
      one: 'Seconde',
    );
    return 'devant $count $_temp0';
  }

  @override
  String get blocklistVersion => 'Version';

  @override
  String get blocklistSyncNow => 'Synchroniser maintenant';

  @override
  String get blocklistSyncing => 'Synchroniser...';

  @override
  String get blocklistSyncSuccess =>
      'Synchronisation des listes de blocage réussie';

  @override
  String get blocklistSyncFailed =>
      'Échec de la synchronisation de la liste de blocage';

  @override
  String personalizedAddedDate(String date) {
    return 'Ajouté à la liste : $date';
  }

  @override
  String get countryFilterTitle =>
      'Bloquer les appels provenant de l\'étranger';

  @override
  String get countryFilterDescription =>
      'Seuls les appels provenant des pays autorisés sont acheminés.';

  @override
  String get countryFilterOff => 'Désactivé';

  @override
  String get allowedCountries => 'Pays autorisés';

  @override
  String get addCountry => 'Ajouter un pays';

  @override
  String get searchCountry => 'Rechercher un pays ou un indicatif téléphonique';

  @override
  String countrySharedCallingCode(String countries) {
    return 'S\'applique également à $countries';
  }

  @override
  String get countryFilterKeepOne => 'Au moins un pays doit rester autorisé.';

  @override
  String get countryFilterBlocked => 'Filtre par pays';

  @override
  String get blockHiddenNumbers =>
      'Bloquer les appels dont le numéro est masqué';

  @override
  String get blockHiddenNumbersDescription =>
      'Les appels dont le numéro n\'est pas transmis sont rejetés.';

  @override
  String get hiddenNumber => 'Numéro masqué';

  @override
  String get hiddenNumberBlocked => 'Anonyme';

  @override
  String get addContact => 'Créer un contact';

  @override
  String get addContactTitle => 'Créer un contact dans la Fritz!Box';

  @override
  String get addContactName => 'Nom';

  @override
  String get addContactNameRequired => 'Veuillez saisir un nom.';

  @override
  String get addContactNumberType => 'Type de numéro';

  @override
  String get numberTypeHome => 'Privé';

  @override
  String get numberTypeMobile => 'Mobile';

  @override
  String get numberTypeWork => 'Professionnel';

  @override
  String get numberTypeFaxHome => 'Fax privé';

  @override
  String get numberTypeFaxWork => 'Fax professionnel';

  @override
  String get addContactVip => 'Personne importante (VIP)';

  @override
  String get addContactPhonebook => 'Répertoire téléphonique';

  @override
  String get addContactChangePhonebook => 'Modifier';

  @override
  String phonebookReadOnly(String name) {
    return '$name (synchronisé, en lecture seule)';
  }

  @override
  String get addContactPickPhonebook =>
      'Veuillez sélectionner le répertoire dans lequel le contact doit être enregistré.';

  @override
  String get addContactNotWritable =>
      'Ce répertoire est synchronisé et en lecture seule. Veuillez en choisir un autre.';

  @override
  String get addContactPhonebookMoved =>
      'Le répertoire enregistré n\'existe plus. Veuillez composer à nouveau le numéro.';

  @override
  String get addContactNoWritablePhonebook =>
      'La Fritz!Box ne dispose pas d\'un répertoire dans lequel il est possible d\'enregistrer des contacts.';

  @override
  String get addContactPhonebooksUnreadable =>
      'Les répertoires téléphoniques de la Fritz!Box n\'ont pas pu être lus. Veuillez réessayer plus tard.';

  @override
  String addContactError(String error) {
    return 'Impossible de créer le contact : $error';
  }

  @override
  String contactAdded(String name) {
    return '$name a été ajouté au répertoire de la Fritz!Box.';
  }

  @override
  String get fritzboxNotReachableForContact =>
      'La Fritz!Box est inaccessible. Les contacts pour les appels Fritz!Box ne peuvent être créés que dans le réseau domestique.';

  @override
  String get noContactsApp =>
      'Aucune application « Contacts » n\'a été trouvée pour créer ce contact.';
}
