// ignore: unused_import
import 'package:intl/intl.dart' as intl;
import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for Chinese (`zh`).
class AppLocalizationsZh extends AppLocalizations {
  AppLocalizationsZh([String locale = 'zh']) : super(locale);

  @override
  String get mailboxForwardingTitle => '呼叫被拦截时的邮箱';

  @override
  String get mailboxForwardingSubtitle => '检查或更改“忙线时转接”设置';

  @override
  String get mailboxForwardingExplanation =>
      'PhoneBlock 会拒接来自被屏蔽号码的来电。此时，您的移动网络会向来电方显示“忙线”状态，并可能将来电转接到您的语音信箱。';

  @override
  String get mailboxForwardingTradeoff =>
      '如果您仅关闭“忙线转接”功能，则“未接听”和“无法接通”时的转接设置将保持不变。此外，即使您亲自拒接来电，呼叫方也会听到忙线音，且无法转接到语音信箱。';

  @override
  String get mailboxForwardingReminder =>
      '在关闭转发功能之前，请检查状态并记下显示的邮箱号码。您可以将其保存在下方，以便日后重新启用。点击这些按钮将打开电话应用并显示相应的代码；请在应用中点击“拨号”。';

  @override
  String get mailboxCheckStatus => '检查状态';

  @override
  String get mailboxDisableBusy => '在忙线时停用邮箱';

  @override
  String get mailboxEnableBusy => '重新启用（撤销）';

  @override
  String get mailboxFallbackTitle => '如果无法重新启用邮件转发功能';

  @override
  String get mailboxNumberHint => '从“检查状态”中获取邮箱号';

  @override
  String get mailboxNumberInvalid => '请仅输入数字，可选地在前面添加一个“+”号。';

  @override
  String get mailboxEnableWithNumber => '使用语音信箱号码启用该功能';

  @override
  String get mailboxCarrierHint =>
      '这些代码在大多数GSM和LTE网络中均可使用。部分运营商使用其他代码。如有需要，请咨询您的运营商。';

  @override
  String get mailboxSmsHint => '此外，许多运营商还允许用户在语音信箱设置中关闭“未接来电”短信通知（即不发送未接来电短信）。';

  @override
  String get mailboxFaq => '更多信息请访问 PhoneBlock';

  @override
  String get mailboxDialerError => '无法打开“电话”应用。';

  @override
  String get mailboxLinkError => '无法打开该网页。';

  @override
  String get mailboxStorageError => '无法保存或加载邮箱号。';

  @override
  String get appTitle => 'PhoneBlock Mobile';

  @override
  String get settings => '设置';

  @override
  String get deleteAll => '全部删除';

  @override
  String get noCallsYet => '尚未过滤来电';

  @override
  String get noCallsDescription => 'PhoneBlock 会自动筛选来电并阻止垃圾邮件电话。';

  @override
  String get blocked => '受阻';

  @override
  String get accepted => '已接受';

  @override
  String get notBlocked => '未封锁';

  @override
  String get missed => '错过';

  @override
  String votes(int count) {
    return '$count票数';
  }

  @override
  String get viewOnPhoneBlock => '在 PhoneBlock 上显示';

  @override
  String get confirmDeleteAll => '删除所有已过滤的通话？';

  @override
  String get confirmDeleteAllMessage => '该操作无法撤销。';

  @override
  String get cancel => '取消';

  @override
  String get delete => '删除';

  @override
  String get settingsTitle => '设置';

  @override
  String get callScreening => '呼叫过滤';

  @override
  String get minSpamReports => '尽量减少垃圾邮件';

  @override
  String minSpamReportsDescription(int count) {
    return '从 $count 信息开始，号码将被屏蔽';
  }

  @override
  String get blockNumberRanges => '区块编号范围';

  @override
  String get blockNumberRangesDescription => '屏蔽垃圾邮件较多的区域';

  @override
  String get minSpamReportsInRange => '在以下领域尽量减少垃圾邮件';

  @override
  String minSpamReportsInRangeDescription(int count) {
    return '从$count信息开始，区域将被封锁';
  }

  @override
  String get about => '关于';

  @override
  String get version => '版本';

  @override
  String get developer => '开发人员';

  @override
  String get developerName => '伯恩哈德-豪马赫';

  @override
  String get diagnosticLog => '诊断规程';

  @override
  String get diagnosticLogShare => '分享';

  @override
  String get diagnosticLogClear => '删除';

  @override
  String get diagnosticLogRefresh => '刷新';

  @override
  String get diagnosticLogEmpty => '日志为空。';

  @override
  String get diagnosticLogReadError => '(日志文件目前无法读取）';

  @override
  String get diagnosticLogClearConfirmTitle => '删除日志？';

  @override
  String get diagnosticLogClearConfirmBody => '删除诊断日志中的所有条目。';

  @override
  String get diagnosticLogShareSubject => 'PhoneBlock 诊断协议';

  @override
  String get website => '网站';

  @override
  String get websiteUrl => 'phoneblock.net';

  @override
  String get sourceCode => '源代码';

  @override
  String get sourceCodeLicense => '开放源代码（GPL-3.0）';

  @override
  String get reportProblem => '报告问题';

  @override
  String get reportProblemSubtitle => 'GitHub 问题';

  @override
  String get aboutDescription => 'PhoneBlock 是一个开放源代码项目，没有跟踪和广告。该服务由捐款资助。';

  @override
  String get donate => '捐赠';

  @override
  String pendingCallsNotification(int count) {
    return '<x1>计数</x1';
  }

  @override
  String get tapToOpen => '轻点打开应用程序';

  @override
  String get setupWelcome => '欢迎访问 PhoneBlock Mobile';

  @override
  String get setupPermissionsRequired => '所需授权';

  @override
  String get grantPermission => '授权';

  @override
  String get continue_ => '更多';

  @override
  String get finish => '准备就绪';

  @override
  String get loginRequired => 'PhoneBlock 注册';

  @override
  String get loginToPhoneBlock => '注册 PhoneBlock';

  @override
  String get verifyingLogin => '登记将被检查...';

  @override
  String get loginFailed => '登录失败';

  @override
  String get loginSuccess => '注册成功！';

  @override
  String get reportAsLegitimate => '报告为合法';

  @override
  String get reportAsSpam => '报告为垃圾邮件';

  @override
  String get viewOnPhoneBlockMenu => '在 PhoneBlock 上查看';

  @override
  String get copyNumber => '副本编号';

  @override
  String get numberCopied => '复制到剪贴板的数字';

  @override
  String get deleteCall => '删除';

  @override
  String get report => '报告';

  @override
  String get notLoggedIn => '尚未注册。请登录。';

  @override
  String reportedAsLegitimate(String phoneNumber) {
    return '$phoneNumber被报告为合法号码';
  }

  @override
  String reportError(String error) {
    return '报告时出错：<x1>错误</x1';
  }

  @override
  String get numberRejectedByServer => '该号码未被服务器接受。请检查格式。';

  @override
  String reportedAsSpam(String phoneNumber) {
    return '$phoneNumber被报告为垃圾邮件';
  }

  @override
  String get selectSpamCategory => '选择垃圾邮件类别';

  @override
  String get errorDeletingAllCalls => '删除所有呼叫时出错';

  @override
  String get errorDeletingCall => '取消通话时出错';

  @override
  String get notLoggedInShort => '未登记';

  @override
  String get errorOpeningPhoneBlock => '打开 PhoneBlock 时出错。';

  @override
  String get permissionNotGranted => '尚未获得授权。';

  @override
  String get setupTitle => 'PhoneBlock Mobile - 设置';

  @override
  String get welcome => '欢迎来到';

  @override
  String get connectPhoneBlockAccount => '连接 PhoneBlock 账户';

  @override
  String get permissions => '授权';

  @override
  String get allowCallFiltering => '允许过滤呼叫';

  @override
  String get done => '准备就绪';

  @override
  String get setupComplete => '安装完毕';

  @override
  String get minReportsCount => '最少信息数量';

  @override
  String callsBlockedAfterReports(int count) {
    return '阻止来自 $count 信息的呼叫';
  }

  @override
  String rangesBlockedAfterReports(int count) {
    return '从$count信息开始，区域将被封锁';
  }

  @override
  String get welcomeMessage =>
      '欢迎访问 PhoneBlock Mobile！\n\n这款应用程序可帮助您自动拦截垃圾电话。您需要在 PhoneBlock.net 注册一个免费账户。\n\n连接您的 PhoneBlock 账户以继续：';

  @override
  String get connectToPhoneBlock => '连接 PhoneBlock';

  @override
  String get connectedToPhoneBlock => '与 PhoneBlock 连接';

  @override
  String get accountConnectedSuccessfully => '✓ 账户连接成功';

  @override
  String get permissionsMessage =>
      '要自动阻止垃圾电话，PhoneBlock Mobile 需要授权才能检查来电。\n\n只有获得授权，应用程序才能正常工作：';

  @override
  String get permissionGranted => '批准';

  @override
  String get permissionGrantedSuccessfully => '✓ 成功获得授权';

  @override
  String get setupCompleteMessage =>
      '安装完毕！\n\nPhoneBlock Mobile 现在可以拦截垃圾电话了。该应用程序会自动筛选来电，并根据 PhoneBlock 数据库拦截已知的垃圾号码。\n\n按 \"完成 \"进入主界面。';

  @override
  String get verifyingLoginTitle => '检查登录';

  @override
  String get loginSuccessMessage => '登录成功！';

  @override
  String get redirectingToSetup => '转发到设施...';

  @override
  String tokenVerificationFailed(String error) {
    return '令牌验证失败：<x1>错误</x1';
  }

  @override
  String get backToSetup => '返回设施';

  @override
  String get tokenBeingVerified => '令牌已检查...';

  @override
  String get failedToOpenPhoneBlock => 'PhoneBlock 无法打开。';

  @override
  String get ratingLegitimate => '合法';

  @override
  String get ratingAdvertising => '广告';

  @override
  String get ratingSpam => '垃圾邮件';

  @override
  String get ratingPingCall => '平移呼叫';

  @override
  String get ratingGamble => '竞赛';

  @override
  String get ratingFraud => '欺诈';

  @override
  String get ratingPoll => '调查';

  @override
  String get noLoginTokenReceived => '未收到登录令牌。';

  @override
  String get settingSaved => '已保存的设置';

  @override
  String get errorSaving => '保存时出错';

  @override
  String ratePhoneNumber(String phoneNumber) {
    return '费率 <x1> 电话号码</x1';
  }

  @override
  String reportsCount(int count) {
    return '<x1>计数</x1';
  }

  @override
  String rangeReportsCount(int count) {
    return '<x1>计数</x1';
  }

  @override
  String legitimateReportsCount(int count) {
    return '<x1>计数</x1';
  }

  @override
  String get noReports => '无信息';

  @override
  String todayTime(String time) {
    return '今天，<x1>时间</x1';
  }

  @override
  String yesterdayTime(String time) {
    return '昨天，<x1>时间</x1';
  }

  @override
  String get callHistoryRetention => '通话记录存储';

  @override
  String retentionPeriodDescription(int days) {
    return '<x1>天数</x1';
  }

  @override
  String get retentionInfinite => '保留所有通话';

  @override
  String retentionDays(int days) {
    return '<x1>天数</x1';
  }

  @override
  String get retentionInfiniteOption => '无限制';

  @override
  String get addCommentSpam => '添加评论（可选）';

  @override
  String get commentHintSpam => '为什么是垃圾邮件？电话的内容是什么？请保持礼貌。';

  @override
  String get addCommentLegitimate => '添加评论（可选）';

  @override
  String get commentHintLegitimate => '为什么这是合法的？谁打电话给你？请保持礼貌。';

  @override
  String get serverSettings => '服务器设置';

  @override
  String get serverSettingsDescription => '管理你的 PhoneBlock 账户设置';

  @override
  String get searchNumber => '搜索号码';

  @override
  String get searchPhoneNumber => '搜索电话号码';

  @override
  String get enterPhoneNumber => '输入电话号码';

  @override
  String get phoneNumberHint => '例如：+49 123 456789';

  @override
  String get search => '搜索';

  @override
  String get invalidPhoneNumber => '请输入有效的电话号码';

  @override
  String get blacklistTitle => '黑名单';

  @override
  String get blacklistDescription => '您已阻止的号码';

  @override
  String get whitelistTitle => '白名单';

  @override
  String get whitelistDescription => '您已标记为合法的号码';

  @override
  String get blacklistEmpty => '您的黑名单是空的';

  @override
  String get whitelistEmpty => '您的白名单是空的';

  @override
  String get blacklistEmptyHelp => '将不需要的电话报告为垃圾邮件，从而增加号码。';

  @override
  String get whitelistEmptyHelp => '将被拦截的来电报告为合法来电，从而增加号码。';

  @override
  String get errorLoadingList => '加载列表出错';

  @override
  String get numberRemovedFromList => '删除数量';

  @override
  String get errorRemovingNumber => '删除数字时出错';

  @override
  String get confirmRemoval => '确认移除';

  @override
  String confirmRemoveFromBlacklist(Object phone) {
    return '从黑名单中删除 $phone 吗？';
  }

  @override
  String confirmRemoveFromWhitelist(Object phone) {
    return '从白名单中删除 $phone 吗？';
  }

  @override
  String get remove => '移除';

  @override
  String get retry => '再试一次';

  @override
  String get editComment => '编辑评论';

  @override
  String get commentLabel => '评论';

  @override
  String get commentHint => '为该号码添加备注';

  @override
  String get save => '节省';

  @override
  String get commentUpdated => '评论已更新';

  @override
  String get errorUpdatingComment => '更新注释时出错';

  @override
  String get notificationsTitle => '通知';

  @override
  String get notificationsDescription => '显示已过滤通话的通知';

  @override
  String get appearance => '外观';

  @override
  String get themeMode => '设计';

  @override
  String get themeModeDescription => '选择浅色或深色设计';

  @override
  String get themeModeSystem => '系统标准';

  @override
  String get themeModeLight => '灯光';

  @override
  String get themeModeDark => '黑暗';

  @override
  String get experimentalFeatures => '实验功能';

  @override
  String get answerbotFeature => '答录机（Answerbot）';

  @override
  String get answerbotFeatureDescription => '实验：在应用程序中管理 Fritz!Box 的垃圾邮件应答机';

  @override
  String get answerbotMenuTitle => '答录机';

  @override
  String get answerbotMenuDescription => '管理垃圾邮件应答机';

  @override
  String potentialSpamLabel(String rating) {
    return '可疑：<x1>评级</x1';
  }

  @override
  String get statistics => '统计资料';

  @override
  String get blockedCallsCount => '被阻止的电话';

  @override
  String get suspiciousCallsCount => '可疑电话';

  @override
  String get fritzboxTitle => '弗里茨盒子';

  @override
  String get fritzboxConnected => '已连接且受保护';

  @override
  String get fritzboxConnectedPlain => '已连接';

  @override
  String get fritzboxOffline => '不详';

  @override
  String get fritzboxError => '连接错误';

  @override
  String get fritzboxNotConfiguredShort => '未设置';

  @override
  String get fritzboxNotConfigured => '无 Fritz！Box 设置';

  @override
  String get fritzboxNotConfiguredDescription => '连接 Fritz！Box，查看座机来电。';

  @override
  String get fritzboxConnect => '连接 Fritz！Box';

  @override
  String get fritzboxDisconnect => '断开 Fritz！Box';

  @override
  String get fritzboxDisconnectTitle => '断开弗里茨！盒子？';

  @override
  String get fritzboxDisconnectMessage => '保存的通话和访问数据将被删除。';

  @override
  String get fritzboxSyncNow => '立即同步';

  @override
  String get fritzboxSyncDescription => '从 Fritz 读取通话清单！';

  @override
  String get fritzboxLogKnownCallers => '记录已知来电者';

  @override
  String get fritzboxLogKnownCallersDescription =>
      '在通话记录中也显示来自Fritz!Box通讯录的号码的来电';

  @override
  String get fritzboxCallFilter => '筛选通话记录';

  @override
  String get fritzboxCallFilterAll => '所有通话';

  @override
  String get fritzboxCallFilterTo => '拨打至';

  @override
  String get fritzboxCallFilterBy => '由……接听';

  @override
  String get fritzboxCallFilterMobile => '手机';

  @override
  String get fritzboxCallFilterMissed => '未接来电';

  @override
  String get fritzboxCallFilterHint => '如果某个组中未勾选任何选项，则会显示所有通话记录。';

  @override
  String get fritzboxCallFilterGone => 'Fritz!Box 中已不存在';

  @override
  String get fritzboxCallFilterRefused => 'Fritz!Box 拒绝了查询电话号码和设备的请求。';

  @override
  String get fritzboxCallFilterFailed => '无法查询 Fritz!Box 的电话号码和设备信息。';

  @override
  String get fritzboxCallFilterFallback => '系统将提供来自以往通话的条目。';

  @override
  String get callListFiltered => '已筛选';

  @override
  String get callListChangeFilter => '更改筛选条件';

  @override
  String get callListNoMatchingCalls => '此筛选条件无通话记录。';

  @override
  String fritzboxSyncComplete(int count) {
    return '<x1>计数</x1';
  }

  @override
  String get fritzboxSyncError => '同步过程中出现错误';

  @override
  String get fritzboxVersion => 'FRITZ！OS 版本';

  @override
  String get fritzboxHost => '地址';

  @override
  String get fritzboxCachedCalls => '保存的通话';

  @override
  String get fritzboxLastSync => '上次同步';

  @override
  String get fritzboxJustNow => '现在';

  @override
  String fritzboxMinutesAgo(int count) {
    return '<x1>计数</x1';
  }

  @override
  String fritzboxHoursAgo(int count) {
    return '<x1>计数</x1';
  }

  @override
  String get fritzboxWizardTitle => '连接 Fritz！Box';

  @override
  String get fritzboxStepDetection => '查找 Fritz！Box';

  @override
  String get fritzboxStepDetectionSubtitle => '网络自动搜索';

  @override
  String get fritzboxStepLogin => '登录';

  @override
  String get fritzboxStepLoginSubtitle => '输入访问数据';

  @override
  String get fritzboxSearching => '搜索 Fritz!Box...';

  @override
  String get fritzboxNotFound => '未找到 Fritz!Box';

  @override
  String get fritzboxNotFoundDescription => '无法自动找到 Fritz！Box。请手动输入地址。';

  @override
  String get fritzboxHostLabel => '弗里茨信箱地址';

  @override
  String get fritzboxRetrySearch => '再次搜索';

  @override
  String get fritzboxManualConnect => '连接';

  @override
  String get fritzboxEnterAddressManually => '手动输入地址';

  @override
  String get fritzboxInvalidAddress => '地址无效。请输入 IP 地址或主机名。';

  @override
  String get fritzboxChooseDevice => '已检测到多台设备。请选择您的 Fritz!Box。';

  @override
  String get localNetworkRationale =>
      '为了查找 Fritz!Box 并与之通信，PhoneBlock 需要访问您的家庭网络。';

  @override
  String get localNetworkAllow => '允许访问';

  @override
  String get localNetworkDenied => '不允许访问家庭网络';

  @override
  String get localNetworkOpenSettings => '打开设置';

  @override
  String get fritzboxLoginDescription =>
      '输入您的 Fritz!Box 访问数据。您可以在 Fritz!Box 用户界面的系统 > Fritz!Box 用户下找到它们。';

  @override
  String get fritzboxShowUsername => '输入用户名';

  @override
  String get fritzboxShowUsernameHint => '通常使用默认用户';

  @override
  String get fritzboxUsernameLabel => '用户名';

  @override
  String get fritzboxPasswordLabel => '密码';

  @override
  String get fritzboxCredentialsNote => '您的访问数据会安全地存储在您的设备上。';

  @override
  String get fritzboxTestAndSave => '测试和保存';

  @override
  String get fritzboxConnectionFailed => '连接失败。请检查访问数据。';

  @override
  String get fritzboxFillAllFields => '请填写所有栏目。';

  @override
  String get fritzboxOfflineBanner => '弗里茨！盒子无法接通 - 显示已保存的呼叫';

  @override
  String get sourceMobile => '移动电话';

  @override
  String get sourceFritzbox => '弗里茨盒子';

  @override
  String get fritzboxStepBlocklist => '垃圾邮件防护';

  @override
  String get fritzboxStepBlocklistSubtitle => '设置拦截列表';

  @override
  String get fritzboxBlocklistDescription => '选择如何保护您的 Fritz!';

  @override
  String get fritzboxCardDavTitle => 'CardDAV 封锁列表';

  @override
  String get fritzboxCardDavDescription =>
      'Fritz！Box 可直接与 PhoneBlock 同步拦截列表。建议使用 FRITZ!OS 7.20 以上版本。';

  @override
  String get fritzboxSkipBlocklist => '稍后设置';

  @override
  String get fritzboxSkipBlocklistDescription => '您可以稍后在设置中激活垃圾邮件保护功能。';

  @override
  String get fritzboxVersionTooOldForCardDav =>
      'CardDAV 需要 FRITZ!OS 7.20 或更新版本。您的 Fritz！Box 使用的是旧版本。';

  @override
  String get fritzboxFinishSetup => '完成设置';

  @override
  String get fritzboxPhoneBlockNotLoggedIn => '请先登录 PhoneBlock。';

  @override
  String get fritzboxCannotGetUsername => '无法检索 PhoneBlock 用户名。';

  @override
  String get fritzboxBlocklistConfigFailed => '无法设置拦截列表。';

  @override
  String get fritzboxNeedsSettingsRight => '为此，Fritz!Box 用户需要“FRITZ!Box 设置”权限。';

  @override
  String get fritzboxCardDavStatus => 'CardDAV 状态';

  @override
  String get fritzboxCardDavStatusSynced => '同步';

  @override
  String get fritzboxCardDavStatusPending => '待同步';

  @override
  String get fritzboxCardDavStatusError => '同步错误';

  @override
  String get fritzboxCardDavStatusDisabled => '已停用';

  @override
  String get fritzboxCardDavNote => 'Fritz!Box 每天午夜同步电话簿一次。';

  @override
  String get fritzboxBlocklistMode => '垃圾邮件保护模式';

  @override
  String get fritzboxBlocklistModeCardDav => 'CardDAV（自动同步）';

  @override
  String get fritzboxBlocklistModeNone => '未启动';

  @override
  String get fritzboxEnableCardDav => '激活 CardDAV';

  @override
  String get fritzboxEnableCardDavDescription => '直接与 Fritz!Box 同步垃圾邮件拦截列表';

  @override
  String get fritzboxCardDavEnabled => '已激活 CardDAV 封锁列表';

  @override
  String get fritzboxDisableCardDav => '删除区块列表';

  @override
  String get fritzboxDisableCardDavTitle => '删除拦截列表？';

  @override
  String get fritzboxDisableCardDavMessage => '从 Fritz 中删除拦截列表！';

  @override
  String get fritzboxDisable => '移除';

  @override
  String get fritzboxCardDavDisabled => '移除拦截名单';

  @override
  String get fritzboxAnswerbotTitle => '答录机';

  @override
  String get fritzboxAnswerbotActive => '应答机已激活';

  @override
  String get fritzboxAnswerbotPaused => '答录机暂停';

  @override
  String get fritzboxAnswerbotNotRegistered => '答录机未连接';

  @override
  String get fritzboxAnswerbotEnabling => '激活答录机...';

  @override
  String get fritzboxAnswerbotDescription => '垃圾电话由 PhoneBlock 应答机自动接听。';

  @override
  String get fritzboxEnableAnswerbot => '激活答录机';

  @override
  String get fritzboxEnableAnswerbotDescription => '由 PhoneBlock 应答机自动应答垃圾电话';

  @override
  String get fritzboxDisableAnswerbot => '移除答录机';

  @override
  String get fritzboxDisableAnswerbotTitle => '移除答录机？';

  @override
  String get fritzboxDisableAnswerbotMessage =>
      '从 Fritz!Box 中移除 PhoneBlock 应答机，并在服务器上停用。';

  @override
  String get fritzboxAnswerbotEnabled => '已启动应答机';

  @override
  String get fritzboxAnswerbotDisabled => '应答机已停用';

  @override
  String get fritzboxAnswerbotSetupFailed => '无法设置应答机。';

  @override
  String get fritzboxAnswerbotStepCreating => '创建应答机...';

  @override
  String get fritzboxAnswerbotStepDetecting => '检查外部接入...';

  @override
  String get fritzboxAnswerbotStepDynDns => '配置 DynDNS...';

  @override
  String get fritzboxAnswerbotStepWaitingDynDns => '等待 DynDNS 注册...';

  @override
  String get fritzboxAnswerbotStepSip => '注册 SIP 设备...';

  @override
  String get fritzboxAnswerbotStepInternetAccess => '激活互联网接入...';

  @override
  String get fritzboxAnswerbotStepEnabling => '激活答录机...';

  @override
  String get fritzboxAnswerbotStepWaiting => '等待注册...';

  @override
  String get fritzboxAnswerbotSetupTitle => '设置答录机';

  @override
  String get fritzboxAnswerbotSetupSuccess => '答录机已成功设置，现在处于激活状态。';

  @override
  String fritzboxAnswerbotSetupErrorDetail(String error) {
    return '错误：<x1>错误</x1';
  }

  @override
  String get fritzboxAnswerbotStepSecondFactor => '请确认您的 Fritz!Box...';

  @override
  String get fritzboxSecondFactorButton => '按下 Fritz!Box 上的任意按钮';

  @override
  String fritzboxSecondFactorDtmf(String code) {
    return '或在已连接的电话上拨打 <x1> 代码</x1';
  }

  @override
  String get fritzboxAnswerbotSettings => '应答机器人设置';

  @override
  String get wildcardRulesHeader => '通配符规则';

  @override
  String get blockedNumbersHeader => '被屏蔽的号码';

  @override
  String get addNumber => '添加编号';

  @override
  String get phoneNumberLabel => '电话号码';

  @override
  String get wildcardToggle => '区块编号范围';

  @override
  String get wildcardOnlyBlacklist => '通配符 (*) 仅可在黑名单中使用。';

  @override
  String get wildcardHint => '屏蔽以此前缀开头的所有号码';

  @override
  String get wildcardTooShort => '前缀必须至少包含一个国家代码（如 +43）';

  @override
  String get wildcardInvalidFormat => '号码格式无效。请使用国际拨号代码（如 +43 或 0043）。';

  @override
  String get wildcardDuplicate => '此号码范围已被封锁。';

  @override
  String get wildcardAdded => '被封锁的号码范围';

  @override
  String get wildcardRemoved => '删除通配符规则';

  @override
  String get wildcardAddFailed => '无法锁定号码范围：PhoneBlock 无法连接。请稍后重试。';

  @override
  String get wildcardRemoveFailed => '无法删除通配符规则：无法连接到 PhoneBlock。请稍后重试。';

  @override
  String confirmRemoveWildcard(String prefix) {
    return '真的要删除通配符规则 $prefix* 吗？';
  }

  @override
  String get numberAdded => '加入黑名单的号码';

  @override
  String get addCommentWildcard => '添加评论（可选）';

  @override
  String get commentHintWildcard => '为什么要屏蔽此号码范围？';

  @override
  String get next => '更多';

  @override
  String get add => '添加';

  @override
  String get onPersonalBlocklist => '在您的阻止名单上';

  @override
  String get wildcardBlocked => '通配符规则';

  @override
  String matchedWildcardFilter(String prefix) {
    return '过滤器：<x1>前缀</x1';
  }

  @override
  String get blocklistCache => '拦截列表缓存';

  @override
  String blocklistCachedEntries(int count) {
    return '$count数字';
  }

  @override
  String blocklistLastSync(String time) {
    return '上次同步';
  }

  @override
  String get blocklistLastSyncNever => '从不';

  @override
  String blocklistLastSyncAgoDays(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '天数',
      one: '日',
    );
    return '在 $count $_temp0 之前';
  }

  @override
  String blocklistLastSyncAgoHours(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '小时数',
      one: '小时',
    );
    return '在 $count $_temp0 之前';
  }

  @override
  String blocklistLastSyncAgoMinutes(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '分钟',
      one: '分钟',
    );
    return '在 $count $_temp0 之前';
  }

  @override
  String blocklistLastSyncAgoSeconds(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '秒数',
      one: '第二',
    );
    return '在 $count $_temp0 之前';
  }

  @override
  String get blocklistVersion => '版本';

  @override
  String get blocklistSyncNow => '立即同步';

  @override
  String get blocklistSyncing => '同步...';

  @override
  String get blocklistSyncSuccess => '拦截列表同步成功';

  @override
  String get blocklistSyncFailed => '拦截列表同步失败';

  @override
  String personalizedAddedDate(String date) {
    return '已添加：<x1>日期</x1';
  }

  @override
  String get countryFilterTitle => '拦截来自国外的来电';

  @override
  String get countryFilterDescription => '仅允许来自允许国家的来电接通。';

  @override
  String get countryFilterOff => '关闭';

  @override
  String get allowedCountries => '允许的国家';

  @override
  String get addCountry => '添加国家';

  @override
  String get searchCountry => '搜索国家或区号';

  @override
  String countrySharedCallingCode(String countries) {
    return '也适用于 $countries';
  }

  @override
  String get countryFilterKeepOne => '必须至少保留一个允许的国家。';

  @override
  String get countryFilterBlocked => '国家过滤器';

  @override
  String get blockHiddenNumbers => '拦截隐藏号码的来电';

  @override
  String get blockHiddenNumbersDescription => '未显示来电号码的电话将被拒接。';

  @override
  String get hiddenNumber => '隐藏号码';

  @override
  String get hiddenNumberBlocked => '匿名';

  @override
  String get addContact => '添加联系人';

  @override
  String get addContactTitle => '在 Fritz!Box 中添加联系人';

  @override
  String get addContactName => '姓名';

  @override
  String get addContactNameRequired => '请输入姓名。';

  @override
  String get addContactNumberType => '号码类型';

  @override
  String get numberTypeHome => '私人';

  @override
  String get numberTypeMobile => '手机';

  @override
  String get numberTypeWork => '商务';

  @override
  String get numberTypeFaxHome => '私人传真';

  @override
  String get numberTypeFaxWork => '商务传真';

  @override
  String get addContactVip => '重要联系人（VIP）';

  @override
  String get addContactPhonebook => '电话簿';

  @override
  String get addContactChangePhonebook => '更改';

  @override
  String phonebookReadOnly(String name) {
    return '$name（已同步，只读）';
  }

  @override
  String get addContactPickPhonebook => '请选择要将该联系人添加到的通讯录。';

  @override
  String get addContactNotWritable => '该电话簿已同步且处于只读状态。请选择另一个。';

  @override
  String get addContactPhonebookMoved => '已保存的通讯录已不存在。请重新拨号。';

  @override
  String get addContactNoWritablePhonebook => 'Fritz!Box 没有可用于添加联系人的通讯录。';

  @override
  String get addContactPhonebooksUnreadable => '无法读取 Fritz!Box 的电话簿。请稍后再试。';

  @override
  String addContactError(String error) {
    return '无法创建联系人：$error';
  }

  @override
  String contactAdded(String name) {
    return '$name 已添加到 Fritz!Box 的通讯录中。';
  }

  @override
  String get fritzboxNotReachableForContact =>
      '无法连接到 Fritz!Box。Fritz!Box 通话的联系人只能在家庭网络中创建。';

  @override
  String get noContactsApp => '未找到可用于创建该联系人的“联系人”应用。';
}
