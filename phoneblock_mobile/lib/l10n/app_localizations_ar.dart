// ignore: unused_import
import 'package:intl/intl.dart' as intl;
import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for Arabic (`ar`).
class AppLocalizationsAr extends AppLocalizations {
  AppLocalizationsAr([String locale = 'ar']) : super(locale);

  @override
  String get mailboxForwardingTitle => 'صندوق البريد عند المكالمات المحجوبة';

  @override
  String get mailboxForwardingSubtitle =>
      'التحقق من إعادة التوجيه عند انشغال الخط أو تغييره';

  @override
  String get mailboxForwardingExplanation =>
      'يقوم تطبيق PhoneBlock برفض المكالمات الواردة من الأرقام المحظورة. وعندئذٍ تُبلغ شبكة الهاتف المحمول المتصل بأن الخط مشغول، وقد تقوم بتحويل المكالمة إلى البريد الصوتي الخاص بك.';

  @override
  String get mailboxForwardingTradeoff =>
      'إذا قمت بتعطيل ميزة إعادة التوجيه عند انشغال الخط فقط، فستبقى ميزات إعادة التوجيه في حالات عدم الرد وعدم إمكانية الوصول دون تغيير. كما أن المتصلين الذين ترفض مكالماتهم بنفسك سيسمعون صوت الانشغال ولن يتمكنوا من الوصول إلى صندوق البريد الصوتي.';

  @override
  String get mailboxForwardingReminder =>
      'قبل إيقاف الخدمة، تحقق من الحالة وقم بتدوين رقم صندوق البريد المعروض. يمكنك حفظه أدناه لاستخدامه لاحقًا عند إعادة تشغيل الخدمة. تفتح الأزرار تطبيق الهاتف مع الرمز المناسب؛ انقر هناك على «اتصال».';

  @override
  String get mailboxCheckStatus => 'التحقق من الحالة';

  @override
  String get mailboxDisableBusy => 'إيقاف تشغيل صندوق البريد عند الانشغال';

  @override
  String get mailboxEnableBusy => 'إعادة التفعيل (إلغاء)';

  @override
  String get mailboxFallbackTitle => 'في حالة تعذر إعادة تفعيل إعادة التوجيه';

  @override
  String get mailboxNumberHint => 'رقم صندوق البريد من «التحقق من الحالة»';

  @override
  String get mailboxNumberInvalid =>
      'أدخل أرقامًا فقط، مع إمكانية إضافة علامة + في البداية.';

  @override
  String get mailboxEnableWithNumber =>
      'تفعيل الخدمة باستخدام رقم صندوق البريد الصوتي';

  @override
  String get mailboxCarrierHint =>
      'تعمل هذه الرموز في معظم شبكات GSM وLTE. يستخدم بعض مزودي الخدمة رموزًا مختلفة. يرجى الاستفسار من مزود الخدمة الخاص بك إذا لزم الأمر.';

  @override
  String get mailboxSmsHint =>
      'كما تتيح العديد من شركات الاتصالات إمكانية تعطيل الرسائل النصية القصيرة المتعلقة بالمكالمات الفائتة التي لا تتضمن رسالة صوتية من خلال إعدادات صندوق البريد الصوتي.';

  @override
  String get mailboxFaq => 'مزيد من المعلومات على PhoneBlock';

  @override
  String get mailboxDialerError => 'تعذر فتح تطبيق الهاتف.';

  @override
  String get mailboxLinkError => 'تعذر فتح الموقع الإلكتروني.';

  @override
  String get mailboxStorageError => 'تعذر حفظ رقم صندوق البريد أو تحميله.';

  @override
  String get appTitle => 'فون بلوك موبايل';

  @override
  String get settings => 'الإعدادات';

  @override
  String get deleteAll => 'حذف الكل';

  @override
  String get noCallsYet => 'لم تتم تصفية أي مكالمات حتى الآن';

  @override
  String get noCallsDescription =>
      'سيعمل PhoneBlock على فحص المكالمات الواردة تلقائياً وحظر المكالمات غير المرغوب فيها.';

  @override
  String get blocked => 'محجوب';

  @override
  String get accepted => 'مقبولة';

  @override
  String get notBlocked => 'غير محجوب';

  @override
  String get missed => 'فائتة';

  @override
  String votes(int count) {
    return '$countالأصوات';
  }

  @override
  String get viewOnPhoneBlock => 'عرض على PhoneBlock';

  @override
  String get confirmDeleteAll => 'حذف جميع المكالمات التي تمت تصفيتها؟';

  @override
  String get confirmDeleteAllMessage => 'لا يمكن التراجع عن هذا الإجراء.';

  @override
  String get cancel => 'إلغاء';

  @override
  String get delete => 'حذف';

  @override
  String get settingsTitle => 'الإعدادات';

  @override
  String get callScreening => 'تصفية المكالمات';

  @override
  String get minSpamReports => 'الحد الأدنى من الرسائل الاقتحامية';

  @override
  String minSpamReportsDescription(int count) {
    return 'يتم حظر الأرقام من $countالرسائل فصاعدًا';
  }

  @override
  String get blockNumberRanges => 'نطاقات أرقام المربع';

  @override
  String get blockNumberRangesDescription =>
      'حظر المناطق التي تحتوي على العديد من الرسائل الاقتحامية';

  @override
  String get minSpamReportsInRange =>
      'الحد الأدنى من الرسائل الاقتحامية في منطقة';

  @override
  String minSpamReportsInRangeDescription(int count) {
    return 'يتم حظر المناطق من $count الرسائل فصاعدًا';
  }

  @override
  String get about => 'نبذة عن';

  @override
  String get version => 'الإصدار';

  @override
  String get developer => 'المطور';

  @override
  String get developerName => 'برنهارد هاوماخر';

  @override
  String get diagnosticLog => 'بروتوكول التشخيص';

  @override
  String get diagnosticLogShare => 'شارك';

  @override
  String get diagnosticLogClear => 'حذف';

  @override
  String get diagnosticLogRefresh => 'تحديث';

  @override
  String get diagnosticLogEmpty => 'السجل فارغ.';

  @override
  String get diagnosticLogReadError => '(ملف السجل غير قابل للقراءة حالياً)';

  @override
  String get diagnosticLogClearConfirmTitle => 'حذف السجل؟';

  @override
  String get diagnosticLogClearConfirmBody =>
      'تتم إزالة جميع الإدخالات في سجل التشخيص.';

  @override
  String get diagnosticLogShareSubject => 'بروتوكول تشخيص كتلة الهاتف';

  @override
  String get website => 'الموقع الإلكتروني';

  @override
  String get websiteUrl => 'Phoneblock.net';

  @override
  String get sourceCode => 'كود المصدر';

  @override
  String get sourceCodeLicense => 'مفتوح المصدر (GPL-3.0)';

  @override
  String get reportProblem => 'الإبلاغ عن مشكلة';

  @override
  String get reportProblemSubtitle => 'مشكلات GitHub';

  @override
  String get aboutDescription =>
      'PhoneBlock هو مشروع مفتوح المصدر بدون تتبع وبدون إعلانات. يتم تمويل الخدمة عن طريق التبرعات.';

  @override
  String get donate => 'التبرعات';

  @override
  String pendingCallsNotification(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '<عدد المكالمات الجديدة التي تمت تصفيتها',
      one: '1 مكالمة جديدة تمت تصفيتها',
    );
    return '$_temp0';
  }

  @override
  String get tapToOpen => 'انقر لفتح التطبيق';

  @override
  String get setupWelcome => 'مرحباً بك في PhoneBlock Mobile';

  @override
  String get setupPermissionsRequired => 'التصاريح المطلوبة';

  @override
  String get grantPermission => 'منح التفويض';

  @override
  String get continue_ => 'المزيد';

  @override
  String get finish => 'جاهز';

  @override
  String get loginRequired => 'التسجيل في PhoneBlock';

  @override
  String get loginToPhoneBlock => 'التسجيل مع PhoneBlock';

  @override
  String get verifyingLogin => 'سيتم التحقق من التسجيل...';

  @override
  String get loginFailed => 'فشل تسجيل الدخول';

  @override
  String get loginSuccess => 'تم التسجيل بنجاح!';

  @override
  String get reportAsLegitimate => 'تقرير شرعي';

  @override
  String get reportAsSpam => 'الإبلاغ عن الرسائل الاقتحامية';

  @override
  String get viewOnPhoneBlockMenu => 'عرض على PhoneBlock';

  @override
  String get copyNumber => 'رقم النسخة';

  @override
  String get numberCopied => 'الرقم المنسوخ إلى الحافظة';

  @override
  String get deleteCall => 'حذف';

  @override
  String get report => 'تقرير';

  @override
  String get notLoggedIn => 'غير مسجل. يرجى تسجيل الدخول';

  @override
  String reportedAsLegitimate(String phoneNumber) {
    return '$phoneNumber الذي تم الإبلاغ عنه على أنه شرعي';
  }

  @override
  String reportError(String error) {
    return 'خطأ عند الإبلاغ: $error';
  }

  @override
  String get numberRejectedByServer =>
      'لم يقبل الخادم الرقم. يرجى التحقق من التنسيق.';

  @override
  String reportedAsSpam(String phoneNumber) {
    return '$phoneNumber الذي تم الإبلاغ عنه كرسالة غير مرغوب فيها';
  }

  @override
  String get selectSpamCategory => 'حدد فئة الرسائل الاقتحامية';

  @override
  String get errorDeletingAllCalls => 'خطأ عند حذف جميع المكالمات';

  @override
  String get errorDeletingCall => 'خطأ عند إلغاء المكالمة';

  @override
  String get notLoggedInShort => 'غير مسجل';

  @override
  String get errorOpeningPhoneBlock => 'خطأ في فتح PhoneBlock.';

  @override
  String get permissionNotGranted => 'لم يتم منح التفويض.';

  @override
  String get setupTitle => 'فون بلوك موبايل - الإعداد';

  @override
  String get welcome => 'مرحباً بك في';

  @override
  String get connectPhoneBlockAccount => 'ربط حساب PhoneBlock';

  @override
  String get permissions => 'التفويضات';

  @override
  String get allowCallFiltering => 'السماح بتصفية المكالمات';

  @override
  String get done => 'جاهز';

  @override
  String get setupComplete => 'اكتمل التثبيت';

  @override
  String get minReportsCount => 'الحد الأدنى لعدد الرسائل';

  @override
  String callsBlockedAfterReports(int count) {
    return 'يتم حظر المكالمات من رسائل $count';
  }

  @override
  String rangesBlockedAfterReports(int count) {
    return 'يتم حظر المناطق من $count الرسائل فصاعدًا';
  }

  @override
  String get welcomeMessage =>
      'مرحباً بك في PhoneBlock Mobile!\n\nيساعدك هذا التطبيق على حظر المكالمات غير المرغوب فيها تلقائيًا. تحتاج إلى حساب مجاني مع PhoneBlock.net.\n\nقم بتوصيل حساب PhoneBlock الخاص بك للمتابعة:';

  @override
  String get connectToPhoneBlock => 'تواصل مع PhoneBlock';

  @override
  String get connectedToPhoneBlock => 'متصل مع PhoneBlock';

  @override
  String get accountConnectedSuccessfully => 'تم توصيل الحساب بنجاح';

  @override
  String get permissionsMessage =>
      'لحظر المكالمات غير المرغوب فيها تلقائياً، يتطلب PhoneBlock Mobile تفويضاً للتحقق من المكالمات الواردة.\n\nهذا التفويض مطلوب لكي يعمل التطبيق:';

  @override
  String get permissionGranted => 'التفويض الممنوح';

  @override
  String get permissionGrantedSuccessfully => 'تم منح التفويض بنجاح';

  @override
  String get setupCompleteMessage =>
      'اكتمل التثبيت!\n\nPhoneBlock Mobile جاهز الآن لحظر المكالمات غير المرغوب فيها. يقوم التطبيق تلقائيًا بفحص المكالمات الواردة وحظر الأرقام المزعجة المعروفة بناءً على قاعدة بيانات PhoneBlock.\n\nاضغط على \"تم\" للانتقال إلى العرض الرئيسي.';

  @override
  String get verifyingLoginTitle => 'تحقق من تسجيل الدخول';

  @override
  String get loginSuccessMessage => 'تم تسجيل الدخول بنجاح!';

  @override
  String get redirectingToSetup => 'إعادة التوجيه إلى المنشأة...';

  @override
  String tokenVerificationFailed(String error) {
    return 'فشل التحقق من الرمز المميز: <x1> خطأ<x1>';
  }

  @override
  String get backToSetup => 'العودة إلى المنشأة';

  @override
  String get tokenBeingVerified => 'يتم التحقق من الرمز المميز...';

  @override
  String get failedToOpenPhoneBlock => 'تعذر فتح \"كتلة الهاتف\".';

  @override
  String get ratingLegitimate => 'شرعي';

  @override
  String get ratingAdvertising => 'الدعاية والإعلان';

  @override
  String get ratingSpam => 'الرسائل الاقتحامية';

  @override
  String get ratingPingCall => 'مكالمة بينغ';

  @override
  String get ratingGamble => 'المنافسة';

  @override
  String get ratingFraud => 'الاحتيال';

  @override
  String get ratingPoll => 'المسح';

  @override
  String get noLoginTokenReceived => 'لم يتم استلام رمز تسجيل الدخول المميز.';

  @override
  String get settingSaved => 'الإعداد المحفوظ';

  @override
  String get errorSaving => 'خطأ عند الحفظ';

  @override
  String ratePhoneNumber(String phoneNumber) {
    return 'معدل $phoneNumber';
  }

  @override
  String reportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count',
      one: '1 شكوى',
    );
    return '$_temp0';
  }

  @override
  String rangeReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count الشكاوى في نطاق الأرقام',
      one: '1 شكوى في نطاق الأرقام',
    );
    return '$_temp0';
  }

  @override
  String legitimateReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$countالرسائل الشرعية',
      one: '1 رسالة شرعية 1 رسالة شرعية',
    );
    return '$_temp0';
  }

  @override
  String get noReports => 'لا توجد رسائل';

  @override
  String todayTime(String time) {
    return 'اليوم، $time';
  }

  @override
  String yesterdayTime(String time) {
    return 'يوم أمس، $time';
  }

  @override
  String get callHistoryRetention => 'تخزين سجل المكالمات';

  @override
  String retentionPeriodDescription(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: 'الاحتفاظ بالمكالمات $days أيام',
      one: 'الاحتفاظ بالمكالمات 1 يوم واحد',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfinite => 'احتفظ بجميع المكالمات';

  @override
  String retentionDays(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: 'أيام $days أيام',
      one: '1 يوم واحد',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfiniteOption => 'غير محدود';

  @override
  String get addCommentSpam => 'إضافة تعليق (اختياري)';

  @override
  String get commentHintSpam =>
      'لماذا هذه رسالة غير مرغوب فيها؟ عن ماذا كانت المكالمة؟ يرجى البقاء مهذباً';

  @override
  String get addCommentLegitimate => 'إضافة تعليق (اختياري)';

  @override
  String get commentHintLegitimate =>
      'لماذا هذا شرعي؟ من اتصل بك؟ يرجى البقاء مهذباً';

  @override
  String get serverSettings => 'إعدادات الخادم';

  @override
  String get serverSettingsDescription =>
      'إدارة إعدادات حساب PhoneBlock الخاص بك';

  @override
  String get searchNumber => 'رقم البحث';

  @override
  String get searchPhoneNumber => 'البحث عن رقم الهاتف';

  @override
  String get enterPhoneNumber => 'أدخل رقم الهاتف';

  @override
  String get phoneNumberHint => 'على سبيل المثال +49 123 123 456789+';

  @override
  String get search => 'بحث';

  @override
  String get invalidPhoneNumber => 'يُرجى إدخال رقم هاتف صحيح';

  @override
  String get blacklistTitle => 'القائمة السوداء';

  @override
  String get blacklistDescription => 'الأرقام التي قمت بحظرها';

  @override
  String get whitelistTitle => 'القائمة البيضاء';

  @override
  String get whitelistDescription => 'الأرقام التي حددتها على أنها شرعية';

  @override
  String get blacklistEmpty => 'قائمتك السوداء فارغة';

  @override
  String get whitelistEmpty => 'قائمتك البيضاء فارغة';

  @override
  String get blacklistEmptyHelp =>
      'إضافة أرقام عن طريق الإبلاغ عن المكالمات غير المرغوب فيها كرسائل غير مرغوب فيها.';

  @override
  String get whitelistEmptyHelp =>
      'إضافة أرقام عن طريق الإبلاغ عن المكالمات المحظورة على أنها مشروعة.';

  @override
  String get errorLoadingList => 'خطأ في تحميل القائمة';

  @override
  String get numberRemovedFromList => 'الرقم الذي تمت إزالته';

  @override
  String get errorRemovingNumber => 'خطأ عند إزالة الرقم';

  @override
  String get confirmRemoval => 'تأكيد الإزالة';

  @override
  String confirmRemoveFromBlacklist(Object phone) {
    return 'إزالة <x1> الهاتف من القائمة السوداء؟';
  }

  @override
  String confirmRemoveFromWhitelist(Object phone) {
    return 'إزالة <x1> الهاتف من القائمة البيضاء؟';
  }

  @override
  String get remove => 'إزالة';

  @override
  String get retry => 'حاول مرة أخرى';

  @override
  String get editComment => 'تعديل التعليق';

  @override
  String get commentLabel => 'تعليق';

  @override
  String get commentHint => 'أضف ملاحظة إلى هذا الرقم';

  @override
  String get save => 'الحفظ';

  @override
  String get commentUpdated => 'تم تحديث التعليق';

  @override
  String get errorUpdatingComment => 'خطأ عند تحديث التعليق';

  @override
  String get notificationsTitle => 'الإشعارات';

  @override
  String get notificationsDescription =>
      'إظهار تنبيهات حول المكالمات التي تمت تصفيتها';

  @override
  String get appearance => 'المظهر';

  @override
  String get themeMode => 'التصميم';

  @override
  String get themeModeDescription => 'اختر تصميماً فاتحاً أو غامقاً';

  @override
  String get themeModeSystem => 'معيار النظام';

  @override
  String get themeModeLight => 'خفيف';

  @override
  String get themeModeDark => 'داكن';

  @override
  String get experimentalFeatures => 'الوظائف التجريبية';

  @override
  String get answerbotFeature => 'جهاز الرد على المكالمات الهاتفي (Answerbot)';

  @override
  String get answerbotFeatureDescription =>
      'تجريبي: إدارة جهاز الرد على الرسائل الاقتحامية للرد على الرسائل الاقتحامية في التطبيق';

  @override
  String get answerbotMenuTitle => 'جهاز الرد الآلي';

  @override
  String get answerbotMenuDescription =>
      'إدارة جهاز الرد على الرسائل الاقتحامية';

  @override
  String potentialSpamLabel(String rating) {
    return 'مشبوه: <x1>التصنيف<x1>';
  }

  @override
  String get statistics => 'الإحصائيات';

  @override
  String get blockedCallsCount => 'المكالمات المحظورة';

  @override
  String get suspiciousCallsCount => 'المكالمات المشبوهة';

  @override
  String get fritzboxTitle => 'فريتز!بوكس';

  @override
  String get fritzboxConnected => 'متصل ومحمي';

  @override
  String get fritzboxConnectedPlain => 'متصل';

  @override
  String get fritzboxOffline => 'غير متوفر';

  @override
  String get fritzboxError => 'خطأ في الاتصال';

  @override
  String get fritzboxNotConfiguredShort => 'لم يتم إعداده';

  @override
  String get fritzboxNotConfigured => 'لا يوجد صندوق فريتز!';

  @override
  String get fritzboxNotConfiguredDescription =>
      'قم بتوصيل جهاز Fritz!Box الخاص بك لمشاهدة المكالمات من خطك الأرضي.';

  @override
  String get fritzboxConnect => 'توصيل فريتز!بوكس';

  @override
  String get fritzboxDisconnect => 'قطع الاتصال فريتز!';

  @override
  String get fritzboxDisconnectTitle => 'افصل صندوق فريتز';

  @override
  String get fritzboxDisconnectMessage =>
      'يتم حذف المكالمات المحفوظة وبيانات الوصول.';

  @override
  String get fritzboxSyncNow => 'المزامنة الآن';

  @override
  String get fritzboxSyncDescription => 'استرداد قائمة المكالمات من فريتز!';

  @override
  String get fritzboxLogKnownCallers => 'تسجيل المتصلين المعروفين';

  @override
  String get fritzboxLogKnownCallersDescription =>
      'عرض المكالمات الواردة من الأرقام الموجودة في دفتر هاتف Fritz!Box في قائمة المكالمات';

  @override
  String get fritzboxCallFilter => 'تصفية قائمة المكالمات';

  @override
  String get fritzboxCallFilterAll => 'جميع المكالمات';

  @override
  String get fritzboxCallFilterTo => 'المكالمات الواردة إلى';

  @override
  String get fritzboxCallFilterBy => 'تم الرد عليه من قبل';

  @override
  String get fritzboxCallFilterMobile => 'الهاتف المحمول';

  @override
  String get fritzboxCallFilterMissed => 'مكالمات فائتة';

  @override
  String get fritzboxCallFilterHint =>
      'في حالة عدم تحديد أي خيار ضمن مجموعة ما، يتم عرض جميع المكالمات.';

  @override
  String get fritzboxCallFilterGone => 'لم يعد موجودًا في جهاز Fritz!Box';

  @override
  String get fritzboxCallFilterRefused =>
      'رفض جهاز Fritz!Box الاستجابة لطلب الحصول على أرقام الهواتف والأجهزة.';

  @override
  String get fritzboxCallFilterFailed =>
      'تعذر الاستعلام عن أرقام الهواتف وأجهزة جهاز Fritz!Box.';

  @override
  String get fritzboxCallFilterFallback =>
      'يتم عرض الإدخالات من المكالمات السابقة.';

  @override
  String get callListFiltered => 'تم التصفية';

  @override
  String get callListChangeFilter => 'تغيير التصفية';

  @override
  String get callListNoMatchingCalls => 'لا توجد مكالمات لهذا الفلتر.';

  @override
  String fritzboxSyncComplete(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '<x1> عدد المكالمات الجديدة المتزامنة',
      one: 'تمت مزامنة 1 مكالمة جديدة',
      zero: 'لا توجد مكالمات جديدة',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxSyncError => 'خطأ أثناء المزامنة';

  @override
  String get fritzboxVersion => 'إصدار FRITZ!OS';

  @override
  String get fritzboxHost => 'العنوان';

  @override
  String get fritzboxCachedCalls => 'المكالمات المحفوظة';

  @override
  String get fritzboxLastSync => 'آخر مزامنة';

  @override
  String get fritzboxJustNow => 'الآن فقط';

  @override
  String fritzboxMinutesAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'قبل $count دقيقة',
      one: 'منذ 1 دقيقة',
    );
    return '$_temp0';
  }

  @override
  String fritzboxHoursAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$countمنذ ساعات مضت',
      one: 'منذ 1 ساعة مضت',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxWizardTitle => 'توصيل فريتز!بوكس';

  @override
  String get fritzboxStepDetection => 'ابحث عن فريتز!';

  @override
  String get fritzboxStepDetectionSubtitle => 'البحث التلقائي في الشبكة';

  @override
  String get fritzboxStepLogin => 'تسجيل الدخول';

  @override
  String get fritzboxStepLoginSubtitle => 'إدخال بيانات الوصول';

  @override
  String get fritzboxSearching => 'ابحث عن Fritz!Box!';

  @override
  String get fritzboxNotFound => 'فريتز! الصندوق غير موجود';

  @override
  String get fritzboxNotFoundDescription =>
      'تعذر العثور على Fritz!Box تلقائياً. الرجاء إدخال العنوان يدوياً.';

  @override
  String get fritzboxHostLabel => 'عنوان صندوق فريتز';

  @override
  String get fritzboxRetrySearch => 'البحث مرة أخرى';

  @override
  String get fritzboxManualConnect => 'الاتصال';

  @override
  String get fritzboxEnterAddressManually => 'إدخال العنوان يدويًّا';

  @override
  String get fritzboxInvalidAddress =>
      'عنوان غير صالح. يرجى إدخال عنوان IP أو اسم مضيف.';

  @override
  String get fritzboxChooseDevice =>
      'تم العثور على عدة أجهزة. يرجى اختيار جهاز Fritz!Box الخاص بك.';

  @override
  String get localNetworkRationale =>
      'لكي يتمكن PhoneBlock من العثور على جهاز Fritz!Box والتواصل معه، فإنه يحتاج إلى الوصول إلى شبكتك المنزلية.';

  @override
  String get localNetworkAllow => 'السماح بالوصول';

  @override
  String get localNetworkDenied => 'الوصول إلى الشبكة المنزلية غير مسموح به';

  @override
  String get localNetworkOpenSettings => 'فتح الإعدادات';

  @override
  String get fritzboxLoginDescription =>
      'أدخل بيانات وصولك إلى Fritz!Box. يمكنك العثور عليها في واجهة مستخدم Fritz!Box ضمن النظام > مستخدم Fritz!Box.';

  @override
  String get fritzboxShowUsername => 'أدخل اسم المستخدم';

  @override
  String get fritzboxShowUsernameHint => 'يتم استخدام المستخدم الافتراضي عادةً';

  @override
  String get fritzboxUsernameLabel => 'اسم المستخدم';

  @override
  String get fritzboxPasswordLabel => 'كلمة المرور';

  @override
  String get fritzboxCredentialsNote =>
      'يتم تخزين بيانات الوصول الخاصة بك بشكل آمن على جهازك.';

  @override
  String get fritzboxTestAndSave => 'الاختبار والحفظ';

  @override
  String get fritzboxConnectionFailed =>
      'فشل الاتصال. يرجى التحقق من بيانات الوصول.';

  @override
  String get fritzboxFillAllFields => 'يرجى ملء جميع الحقول.';

  @override
  String get fritzboxOfflineBanner =>
      'لا يمكن الوصول إلى صندوق فريتز! - إظهار المكالمات المحفوظة';

  @override
  String get sourceMobile => 'الهاتف المحمول';

  @override
  String get sourceFritzbox => 'فريتز!بوكس';

  @override
  String get fritzboxStepBlocklist => 'الحماية من الرسائل غير المرغوب فيها';

  @override
  String get fritzboxStepBlocklistSubtitle => 'إعداد قائمة الحظر';

  @override
  String get fritzboxBlocklistDescription =>
      'حدد كيفية حماية جهاز Fritz!Box الخاص بك من المكالمات غير المرغوب فيها.';

  @override
  String get fritzboxCardDavTitle => 'قائمة حظر CardDAV';

  @override
  String get fritzboxCardDavDescription =>
      'يقوم Fritz!Box بمزامنة قائمة الحظر مباشرةً مع PhoneBlock. موصى به لـ FRITZ!OS 7.20+.';

  @override
  String get fritzboxSkipBlocklist => 'الإعداد لاحقاً';

  @override
  String get fritzboxSkipBlocklistDescription =>
      'يمكنك تفعيل الحماية من الرسائل غير المرغوب فيها لاحقاً في الإعدادات.';

  @override
  String get fritzboxVersionTooOldForCardDav =>
      'يتطلب CardDAV إصدار FRITZ!OS 7.20 أو أحدث. يحتوي Fritz!Box الخاص بك على إصدار أقدم.';

  @override
  String get fritzboxFinishSetup => 'إنهاء الإعداد النهائي';

  @override
  String get fritzboxPhoneBlockNotLoggedIn =>
      'يرجى تسجيل الدخول إلى PhoneBlock أولاً.';

  @override
  String get fritzboxCannotGetUsername => 'تعذر استرداد اسم مستخدم PhoneBlock.';

  @override
  String get fritzboxBlocklistConfigFailed => 'تعذر إعداد قائمة الحظر.';

  @override
  String get fritzboxNeedsSettingsRight =>
      'ولذلك، يحتاج مستخدم جهاز Fritz!Box إلى حق «إعدادات Fritz!Box».';

  @override
  String get fritzboxCardDavStatus => 'حالة CardDAV';

  @override
  String get fritzboxCardDavStatusSynced => 'متزامن';

  @override
  String get fritzboxCardDavStatusPending => 'المزامنة معلقة';

  @override
  String get fritzboxCardDavStatusError => 'خطأ في المزامنة';

  @override
  String get fritzboxCardDavStatusDisabled => 'معطلة';

  @override
  String get fritzboxCardDavNote =>
      'يقوم Fritz!Box بمزامنة دفتر الهاتف مرة واحدة يومياً في منتصف الليل.';

  @override
  String get fritzboxBlocklistMode => 'وضع الحماية من الرسائل غير المرغوب فيها';

  @override
  String get fritzboxBlocklistModeCardDav => 'CardDAV (المزامنة التلقائية)';

  @override
  String get fritzboxBlocklistModeNone => 'غير مفعل';

  @override
  String get fritzboxEnableCardDav => 'تنشيط CardDAV';

  @override
  String get fritzboxEnableCardDavDescription =>
      'مزامنة قائمة حظر الرسائل غير المرغوب فيها مباشرة مع Fritz!Box';

  @override
  String get fritzboxCardDavEnabled => 'تم تنشيط قائمة حظر CardDAV';

  @override
  String get fritzboxDisableCardDav => 'إزالة قائمة الحظر';

  @override
  String get fritzboxDisableCardDavTitle => 'إزالة قائمة الحظر؟';

  @override
  String get fritzboxDisableCardDavMessage => 'تمت إزالة قائمة الحظر من فريتز!';

  @override
  String get fritzboxDisable => 'إزالة';

  @override
  String get fritzboxCardDavDisabled => 'تمت إزالة قائمة الحظر';

  @override
  String get fritzboxAnswerbotTitle => 'جهاز الرد الآلي';

  @override
  String get fritzboxAnswerbotActive => 'جهاز الرد الآلي نشط';

  @override
  String get fritzboxAnswerbotPaused => 'تم إيقاف الرد الآلي مؤقتاً';

  @override
  String get fritzboxAnswerbotNotRegistered => 'جهاز الرد الآلي غير متصل';

  @override
  String get fritzboxAnswerbotEnabling => 'تفعيل جهاز الرد الآلي...';

  @override
  String get fritzboxAnswerbotDescription =>
      'يتم الرد على مكالمات الرسائل الاقتحامية (SPAM) تلقائياً بواسطة جهاز الرد الآلي على الهاتف.';

  @override
  String get fritzboxEnableAnswerbot => 'تنشيط جهاز الرد على المكالمات';

  @override
  String get fritzboxEnableAnswerbotDescription =>
      'قم بالرد على مكالمات الرسائل الاقتحامية (SPAM) تلقائياً بواسطة جهاز الرد الآلي على الهاتف';

  @override
  String get fritzboxDisableAnswerbot => 'إزالة جهاز الرد على المكالمات';

  @override
  String get fritzboxDisableAnswerbotTitle => 'إزالة جهاز الرد الآلي؟';

  @override
  String get fritzboxDisableAnswerbotMessage =>
      'تتم إزالة جهاز الرد الآلي PhoneBlock من Fritz!Box وإلغاء تنشيطه على الخادم.';

  @override
  String get fritzboxAnswerbotEnabled => 'تم تنشيط جهاز الرد الآلي';

  @override
  String get fritzboxAnswerbotDisabled => 'تم إلغاء تنشيط جهاز الرد الآلي';

  @override
  String get fritzboxAnswerbotSetupFailed => 'تعذر إعداد جهاز الرد الآلي.';

  @override
  String get fritzboxAnswerbotStepCreating => 'إنشاء جهاز الرد الآلي...';

  @override
  String get fritzboxAnswerbotStepDetecting => 'تحقق من الوصول الخارجي...';

  @override
  String get fritzboxAnswerbotStepDynDns => 'تكوين DynDNS...';

  @override
  String get fritzboxAnswerbotStepWaitingDynDns => 'في انتظار تسجيل DynDNS...';

  @override
  String get fritzboxAnswerbotStepSip => 'تسجيل جهاز SIP...';

  @override
  String get fritzboxAnswerbotStepInternetAccess =>
      'قم بتفعيل الوصول إلى الإنترنت...';

  @override
  String get fritzboxAnswerbotStepEnabling => 'تنشيط جهاز الرد الآلي...';

  @override
  String get fritzboxAnswerbotStepWaiting => 'في انتظار التسجيل...';

  @override
  String get fritzboxAnswerbotSetupTitle => 'إعداد جهاز الرد الآلي';

  @override
  String get fritzboxAnswerbotSetupSuccess =>
      'تم إعداد جهاز الرد الآلي بنجاح وهو الآن نشط.';

  @override
  String fritzboxAnswerbotSetupErrorDetail(String error) {
    return 'خطأ: $error';
  }

  @override
  String get fritzboxAnswerbotStepSecondFactor =>
      'يُرجى تأكيد الوصول إلى صندوق فريتز!بوكس...';

  @override
  String get fritzboxSecondFactorButton => 'اضغط على أي زر في صندوق فريتز!';

  @override
  String fritzboxSecondFactorDtmf(String code) {
    return 'أو اطلب <x1> الرمز <x1> على هاتف متصل';
  }

  @override
  String get fritzboxAnswerbotSettings => 'إعدادات روبوت الإجابة';

  @override
  String get wildcardRulesHeader => 'قواعد أحرف البدل';

  @override
  String get blockedNumbersHeader => 'الأرقام المحظورة';

  @override
  String get addNumber => 'إضافة رقم';

  @override
  String get phoneNumberLabel => 'رقم الهاتف';

  @override
  String get wildcardToggle => 'نطاق رقم المربع';

  @override
  String get wildcardOnlyBlacklist =>
      'لا يُسمح باستخدام أحرف البدل (*) إلا في قائمة الحظر.';

  @override
  String get wildcardHint => 'يحظر جميع الأرقام التي تبدأ بهذه البادئة';

  @override
  String get wildcardTooShort =>
      'يجب أن تحتوي البادئة على رمز بلد واحد على الأقل (على سبيل المثال +43)';

  @override
  String get wildcardInvalidFormat =>
      'تنسيق الرقم غير صالح. يرجى استخدام رمز الاتصال الدولي (على سبيل المثال +43 أو 0043).';

  @override
  String get wildcardDuplicate => 'نطاق هذا الرقم محظور بالفعل.';

  @override
  String get wildcardAdded => 'تم حظر نطاق الأرقام';

  @override
  String get wildcardRemoved => 'تمت إزالة قاعدة أحرف البدل';

  @override
  String get wildcardAddFailed =>
      'تعذر حظر نطاق الأرقام: PhoneBlock غير متاح. يرجى إعادة المحاولة لاحقًا.';

  @override
  String get wildcardRemoveFailed =>
      'تعذر إزالة قاعدة البدل: PhoneBlock غير متاح. يرجى إعادة المحاولة لاحقًا.';

  @override
  String confirmRemoveWildcard(String prefix) {
    return 'حقًا إزالة قاعدة حرف البدل $prefix*؟';
  }

  @override
  String get numberAdded => 'الرقم المضاف إلى القائمة السوداء';

  @override
  String get addCommentWildcard => 'إضافة تعليق (اختياري)';

  @override
  String get commentHintWildcard => 'لماذا تحجب هذا النطاق من الأرقام؟';

  @override
  String get next => 'المزيد';

  @override
  String get add => 'إضافة';

  @override
  String get onPersonalBlocklist => 'في قائمة الحظر';

  @override
  String get wildcardBlocked => 'قاعدة أحرف البدل';

  @override
  String matchedWildcardFilter(String prefix) {
    return 'التصفية: $prefix';
  }

  @override
  String get blocklistCache => 'ذاكرة التخزين المؤقت لقائمة الحظر';

  @override
  String blocklistCachedEntries(int count) {
    return 'العدد $count الأرقام';
  }

  @override
  String blocklistLastSync(String time) {
    return 'آخر مزامنة';
  }

  @override
  String get blocklistLastSyncNever => 'أبداً';

  @override
  String blocklistLastSyncAgoDays(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'الأيام',
      one: 'اليوم',
    );
    return 'قبل $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoHours(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'الساعات',
      one: 'ساعة',
    );
    return 'قبل $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoMinutes(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'الدقائق',
      one: 'دقيقة',
    );
    return 'قبل $count $_temp0';
  }

  @override
  String blocklistLastSyncAgoSeconds(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'الثواني',
      one: 'الثاني',
    );
    return 'قبل $count $_temp0';
  }

  @override
  String get blocklistVersion => 'الإصدار';

  @override
  String get blocklistSyncNow => 'المزامنة الآن';

  @override
  String get blocklistSyncing => 'مزامنة...';

  @override
  String get blocklistSyncSuccess => 'تمت مزامنة قائمة الحظر بنجاح';

  @override
  String get blocklistSyncFailed => 'فشل مزامنة قائمة الحظر';

  @override
  String personalizedAddedDate(String date) {
    return 'تمت الإضافة: $date';
  }

  @override
  String get countryFilterTitle => 'حظر المكالمات الواردة من الخارج';

  @override
  String get countryFilterDescription =>
      'لا يتم تمرير سوى المكالمات الواردة من البلدان المسموح بها.';

  @override
  String get countryFilterOff => 'إيقاف';

  @override
  String get allowedCountries => 'الدول المسموح بها';

  @override
  String get addCountry => 'إضافة بلد';

  @override
  String get searchCountry => 'البحث عن البلد أو الرمز الهاتفي';

  @override
  String countrySharedCallingCode(String countries) {
    return 'ينطبق ذلك أيضًا على $countries';
  }

  @override
  String get countryFilterKeepOne =>
      'يجب أن يبقى بلد واحد على الأقل مسموحًا به.';

  @override
  String get countryFilterBlocked => 'مرشح البلدان';

  @override
  String get blockHiddenNumbers => 'حظر المكالمات ذات الأرقام المخفية';

  @override
  String get blockHiddenNumbersDescription =>
      'يتم رفض المكالمات التي لا يتم إرسال رقم المتصل فيها.';

  @override
  String get hiddenNumber => 'رقم محجوب';

  @override
  String get hiddenNumberBlocked => 'مجهول';

  @override
  String get addContact => 'إنشاء جهة اتصال';

  @override
  String get addContactTitle => 'إنشاء جهة اتصال في جهاز Fritz!Box';

  @override
  String get addContactName => 'الاسم';

  @override
  String get addContactNameRequired => 'يرجى إدخال اسم.';

  @override
  String get addContactNumberType => 'نوع الرقم';

  @override
  String get numberTypeHome => 'خاص';

  @override
  String get numberTypeMobile => 'جوال';

  @override
  String get numberTypeWork => 'للأغراض التجارية';

  @override
  String get numberTypeFaxHome => 'فاكس خاص';

  @override
  String get numberTypeFaxWork => 'فاكس تجاري';

  @override
  String get addContactVip => 'شخص مهم (VIP)';

  @override
  String get addContactPhonebook => 'دليل الهاتف';

  @override
  String get addContactChangePhonebook => 'تغيير';

  @override
  String phonebookReadOnly(String name) {
    return '$name (متزامن، محمي ضد الكتابة)';
  }

  @override
  String get addContactPickPhonebook =>
      'يرجى اختيار دفتر الهاتف الذي سيتم إدراج جهة الاتصال فيه.';

  @override
  String get addContactNotWritable =>
      'دفتر العناوين هذا متزامن ومحمي ضد الكتابة. يرجى اختيار دفتر عناوين آخر.';

  @override
  String get addContactPhonebookMoved =>
      'دفتر العناوين المخزن لم يعد موجودًا. يرجى إعادة الاتصال.';

  @override
  String get addContactNoWritablePhonebook =>
      'لا يحتوي جهاز Fritz!Box على دليل هاتف يمكن إدخال جهات الاتصال فيه.';

  @override
  String get addContactPhonebooksUnreadable =>
      'تعذر قراءة دفاتر الهاتف الخاصة بـ Fritz!Box. يرجى إعادة المحاولة لاحقًا.';

  @override
  String addContactError(String error) {
    return 'تعذر إنشاء جهة الاتصال: $error';
  }

  @override
  String contactAdded(String name) {
    return 'تم إدراج $name في دفتر العناوين الخاص بجهاز Fritz!Box.';
  }

  @override
  String get fritzboxNotReachableForContact =>
      'Fritz!Box غير متاح. لا يمكن إنشاء جهات اتصال لمكالمات Fritz!Box إلا داخل الشبكة المنزلية.';

  @override
  String get noContactsApp =>
      'لم يتم العثور على تطبيق \"جهات الاتصال\" الذي يمكن من خلاله إنشاء جهة الاتصال.';
}
