// ignore: unused_import
import 'package:intl/intl.dart' as intl;
import 'app_localizations.dart';

// ignore_for_file: type=lint

/// The translations for Ukrainian (`uk`).
class AppLocalizationsUk extends AppLocalizations {
  AppLocalizationsUk([String locale = 'uk']) : super(locale);

  @override
  String get mailboxForwardingTitle =>
      'Поштова скринька у разі заблокованих дзвінків';

  @override
  String get mailboxForwardingSubtitle =>
      'Перевірка або зміна налаштувань переадресації при зайнятій лінії';

  @override
  String get mailboxForwardingExplanation =>
      'PhoneBlock відхиляє дзвінки з заблокованих номерів. Ваш оператор мобільного зв’язку повідомляє абоненту, що лінія зайнята, і, можливо, переадресовує дзвінок на вашу голосову пошту.';

  @override
  String get mailboxForwardingTradeoff =>
      'Якщо ви вимкнете лише переадресацію при зайнятій лінії, налаштування переадресації при відмові від дзвінка та недоступності залишаться без змін. Також абоненти, дзвінки яких ви відхиляєте самостійно, почують сигнал «зайнято» і не зможуть додзвонитися до голосової пошти.';

  @override
  String get mailboxForwardingReminder =>
      'Перед вимкненням перевірте стан і запишіть номер поштової скриньки, що відображається. Ви можете зберегти його нижче для подальшого повторного увімкнення. Ці кнопки відкривають додаток «Телефон» із відповідним кодом; там натисніть «Зателефонувати».';

  @override
  String get mailboxCheckStatus => 'Перевірити стан';

  @override
  String get mailboxDisableBusy => 'Вимкнути переадресацію при зайнятості';

  @override
  String get mailboxEnableBusy => 'Увімкнути знову (скасувати)';

  @override
  String get mailboxFallbackTitle =>
      'Якщо не вдається знову увімкнути переадресацію';

  @override
  String get mailboxNumberHint =>
      'Номер поштової скриньки з розділу «Перевірити стан»';

  @override
  String get mailboxNumberInvalid =>
      'Введіть лише цифри та, за бажанням, знак «+» на початку.';

  @override
  String get mailboxEnableWithNumber =>
      'Увімкнути за номером поштової скриньки';

  @override
  String get mailboxCarrierHint =>
      'Ці коди працюють у більшості мереж GSM та LTE. Деякі оператори використовують інші коди. У разі необхідності зверніться до свого оператора.';

  @override
  String get mailboxSmsHint =>
      'Багато операторів також дозволяють у налаштуваннях голосової пошти відключити SMS-повідомлення про пропущені дзвінки без повідомлення.';

  @override
  String get mailboxFaq => 'Додаткова інформація на сайті PhoneBlock';

  @override
  String get mailboxDialerError => 'Не вдалося відкрити додаток «Телефон».';

  @override
  String get mailboxLinkError => 'Не вдалося відкрити веб-сторінку.';

  @override
  String get mailboxStorageError =>
      'Не вдалося зберегти або завантажити номер поштової скриньки.';

  @override
  String get appTitle => 'PhoneBlock Mobile';

  @override
  String get settings => 'Налаштування';

  @override
  String get deleteAll => 'Видалити все';

  @override
  String get noCallsYet => 'Ще немає відфільтрованих дзвінків';

  @override
  String get noCallsDescription =>
      'PhoneBlock автоматично перевірятиме вхідні дзвінки та блокуватиме СПАМ-дзвінки.';

  @override
  String get blocked => 'Заблоковано.';

  @override
  String get accepted => 'Прийнято';

  @override
  String get notBlocked => 'Не заблоковано';

  @override
  String get missed => 'Промахнувся.';

  @override
  String votes(int count) {
    return '$count голоси';
  }

  @override
  String get viewOnPhoneBlock => 'Показати на PhoneBlock';

  @override
  String get confirmDeleteAll => 'Видалити всі відфільтровані дзвінки?';

  @override
  String get confirmDeleteAllMessage => 'Цю дію не можна скасувати.';

  @override
  String get cancel => 'Скасувати';

  @override
  String get delete => 'Видалити';

  @override
  String get settingsTitle => 'Налаштування';

  @override
  String get callScreening => 'Фільтрація дзвінків';

  @override
  String get minSpamReports => 'Мінімум СПАМ-повідомлень';

  @override
  String minSpamReportsDescription(int count) {
    return 'Номери блокуються, починаючи з $count повідомлень і далі';
  }

  @override
  String get blockNumberRanges => 'Діапазони номерів блоків';

  @override
  String get blockNumberRangesDescription =>
      'Блокувати області з великою кількістю спам-повідомлень';

  @override
  String get minSpamReportsInRange => 'Мінімум СПАМ-повідомлень в області';

  @override
  String minSpamReportsInRangeDescription(int count) {
    return 'Області блокуються, починаючи з $count повідомлень і далі';
  }

  @override
  String get about => 'Про';

  @override
  String get version => 'Версія';

  @override
  String get developer => 'Розробник';

  @override
  String get developerName => 'Бернхард Гаумахер';

  @override
  String get diagnosticLog => 'Діагностичний протокол';

  @override
  String get diagnosticLogShare => 'Поділіться';

  @override
  String get diagnosticLogClear => 'Видалити';

  @override
  String get diagnosticLogRefresh => 'Оновити';

  @override
  String get diagnosticLogEmpty => 'Журнал порожній.';

  @override
  String get diagnosticLogReadError => '(Файл журналу наразі не читається)';

  @override
  String get diagnosticLogClearConfirmTitle => 'Видалити журнал?';

  @override
  String get diagnosticLogClearConfirmBody =>
      'Всі записи в діагностичному журналі видаляються.';

  @override
  String get diagnosticLogShareSubject => 'Протокол діагностики PhoneBlock';

  @override
  String get website => 'Веб-сайт';

  @override
  String get websiteUrl => 'phoneblock.net';

  @override
  String get sourceCode => 'Вихідний код';

  @override
  String get sourceCodeLicense => 'Відкритий вихідний код (GPL-3.0)';

  @override
  String get reportProblem => 'Повідомити про проблему';

  @override
  String get reportProblemSubtitle => 'Проблеми GitHub';

  @override
  String get aboutDescription =>
      'PhoneBlock - це проект з відкритим вихідним кодом, без трекінгу і без реклами. Сервіс фінансується за рахунок пожертвувань.';

  @override
  String get donate => 'Пожертви';

  @override
  String pendingCallsNotification(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count нових відфільтрованих викликів',
      one: '1 новий відфільтрований дзвінок',
    );
    return '$_temp0';
  }

  @override
  String get tapToOpen => 'Натисніть, щоб відкрити програму';

  @override
  String get setupWelcome => 'Ласкаво просимо до PhoneBlock Mobile';

  @override
  String get setupPermissionsRequired => 'Необхідні дозволи';

  @override
  String get grantPermission => 'Авторизація гранту';

  @override
  String get continue_ => 'Далі';

  @override
  String get finish => 'Готово.';

  @override
  String get loginRequired => 'Реєстрація в PhoneBlock';

  @override
  String get loginToPhoneBlock => 'Зареєструйтеся в PhoneBlock';

  @override
  String get verifyingLogin => 'Реєстрація буде перевірена...';

  @override
  String get loginFailed => 'Не вдалося увійти в систему';

  @override
  String get loginSuccess => 'Реєстрацію успішно завершено!';

  @override
  String get reportAsLegitimate => 'Звітуйте як легітимні';

  @override
  String get reportAsSpam => 'Повідомити про спам';

  @override
  String get viewOnPhoneBlockMenu => 'Переглянути на PhoneBlock';

  @override
  String get copyNumber => 'Номер копії';

  @override
  String get numberCopied => 'Номер скопійовано в буфер обміну';

  @override
  String get deleteCall => 'Видалити';

  @override
  String get report => 'Звіт';

  @override
  String get notLoggedIn => 'Ви не зареєстровані. Будь ласка, увійдіть.';

  @override
  String reportedAsLegitimate(String phoneNumber) {
    return '$phoneNumber повідомлено як легітимний';
  }

  @override
  String reportError(String error) {
    return 'Помилка під час звітування: $error';
  }

  @override
  String get numberRejectedByServer =>
      'Сервер не прийняв цей номер. Будь ласка, перевірте формат.';

  @override
  String reportedAsSpam(String phoneNumber) {
    return '$phoneNumber повідомлено як СПАМ';
  }

  @override
  String get selectSpamCategory => 'Виберіть категорію СПАМу';

  @override
  String get errorDeletingAllCalls => 'Помилка при видаленні всіх викликів';

  @override
  String get errorDeletingCall => 'Помилка при скасуванні виклику';

  @override
  String get notLoggedInShort => 'Не зареєстровано';

  @override
  String get errorOpeningPhoneBlock => 'Помилка при відкритті PhoneBlock.';

  @override
  String get permissionNotGranted => 'Дозвіл не надано.';

  @override
  String get setupTitle => 'PhoneBlock Mobile - Налаштування';

  @override
  String get welcome => 'Ласкаво просимо до';

  @override
  String get connectPhoneBlockAccount =>
      'Підключіть обліковий запис PhoneBlock';

  @override
  String get permissions => 'Дозволи';

  @override
  String get allowCallFiltering => 'Дозвольте фільтрувати дзвінки';

  @override
  String get done => 'Готово.';

  @override
  String get setupComplete => 'Встановлення завершено';

  @override
  String get minReportsCount => 'Мінімальна кількість повідомлень';

  @override
  String callsBlockedAfterReports(int count) {
    return 'Дзвінки блокуються з повідомлень $count';
  }

  @override
  String rangesBlockedAfterReports(int count) {
    return 'Області блокуються, починаючи з $count повідомлень і далі';
  }

  @override
  String get welcomeMessage =>
      'Ласкаво просимо до PhoneBlock Mobile!\n\nЦя програма допоможе вам автоматично блокувати спам-дзвінки. Вам потрібен безкоштовний обліковий запис на PhoneBlock.net.\n\nПідключіть свій обліковий запис PhoneBlock, щоб продовжити:';

  @override
  String get connectToPhoneBlock => 'Підключіться до PhoneBlock';

  @override
  String get connectedToPhoneBlock => 'Підключено до PhoneBlock';

  @override
  String get accountConnectedSuccessfully =>
      '✓ Обліковий запис успішно підключено';

  @override
  String get permissionsMessage =>
      'Щоб автоматично блокувати спам-дзвінки, PhoneBlock Mobile вимагає авторизації для перевірки вхідних дзвінків.\n\nЦя авторизація необхідна для роботи програми:';

  @override
  String get permissionGranted => 'Дозвіл надано';

  @override
  String get permissionGrantedSuccessfully => '✓ Авторизація успішно надана';

  @override
  String get setupCompleteMessage =>
      'Встановлення завершено!\n\nPhoneBlock Mobile тепер готовий до блокування спам-дзвінків. Додаток автоматично перевіряє вхідні дзвінки та блокує відомі спам-номера на основі бази даних PhoneBlock.\n\nНатисніть \"Готово\", щоб перейти до головного вікна.';

  @override
  String get verifyingLoginTitle => 'Перевірте логін';

  @override
  String get loginSuccessMessage => 'Успішний вхід!';

  @override
  String get redirectingToSetup => 'Пересилання на об\'єкт...';

  @override
  String tokenVerificationFailed(String error) {
    return 'Не вдалося перевірити токен: $error';
  }

  @override
  String get backToSetup => 'Повертаємося на об\'єкт';

  @override
  String get tokenBeingVerified => 'Токен перевірено...';

  @override
  String get failedToOpenPhoneBlock => 'Не вдалося відкрити PhoneBlock.';

  @override
  String get ratingLegitimate => 'Легітимний';

  @override
  String get ratingAdvertising => 'Реклама';

  @override
  String get ratingSpam => 'СПАМ';

  @override
  String get ratingPingCall => 'Пінг-дзвінок';

  @override
  String get ratingGamble => 'Конкуренція';

  @override
  String get ratingFraud => 'Шахрайство';

  @override
  String get ratingPoll => 'Опитування';

  @override
  String get noLoginTokenReceived => 'Токен для входу не отримано.';

  @override
  String get settingSaved => 'Налаштування збережено';

  @override
  String get errorSaving => 'Помилка при збереженні';

  @override
  String ratePhoneNumber(String phoneNumber) {
    return 'Оцініть $phoneNumber';
  }

  @override
  String reportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count скарги',
      one: '1 Скарга',
    );
    return '$_temp0';
  }

  @override
  String rangeReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Скарги в діапазоні кількості',
      one: '1 Скарга в діапазоні чисел',
    );
    return '$_temp0';
  }

  @override
  String legitimateReportsCount(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count Легітимні повідомлення',
      one: '1 Легітимне повідомлення',
    );
    return '$_temp0';
  }

  @override
  String get noReports => 'Немає повідомлень';

  @override
  String todayTime(String time) {
    return 'Сьогодні, $time';
  }

  @override
  String yesterdayTime(String time) {
    return 'Вчора, $time';
  }

  @override
  String get callHistoryRetention => 'Зберігання історії дзвінків';

  @override
  String retentionPeriodDescription(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: 'Зберігати дзвінки $days днів',
      one: 'Зберігайте дзвінки 1 день',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfinite => 'Тримайте всі дзвінки';

  @override
  String retentionDays(int days) {
    String _temp0 = intl.Intl.pluralLogic(
      days,
      locale: localeName,
      other: '$days дні',
      one: '1 день',
    );
    return '$_temp0';
  }

  @override
  String get retentionInfiniteOption => 'Необмежена';

  @override
  String get addCommentSpam => 'Додати коментар (необов\'язково)';

  @override
  String get commentHintSpam =>
      'Чому це спам? З якого приводу дзвонили? Будь ласка, залишайтеся ввічливими.';

  @override
  String get addCommentLegitimate => 'Додати коментар (необов\'язково)';

  @override
  String get commentHintLegitimate =>
      'Чому це законно? Хто вам дзвонив? Будь ласка, будьте ввічливі.';

  @override
  String get serverSettings => 'Налаштування сервера';

  @override
  String get serverSettingsDescription =>
      'Керування налаштуваннями облікового запису PhoneBlock';

  @override
  String get searchNumber => 'Номер пошуку';

  @override
  String get searchPhoneNumber => 'Пошук за номером телефону';

  @override
  String get enterPhoneNumber => 'Введіть номер телефону';

  @override
  String get phoneNumberHint => 'наприклад, +49 123 456789';

  @override
  String get search => 'Пошук';

  @override
  String get invalidPhoneNumber => 'Будь ласка, введіть дійсний номер телефону';

  @override
  String get blacklistTitle => 'Чорний список';

  @override
  String get blacklistDescription => 'Номери, заблоковані вами';

  @override
  String get whitelistTitle => 'Білий список';

  @override
  String get whitelistDescription => 'Номери, які ви позначили як легітимні';

  @override
  String get blacklistEmpty => 'Ваш чорний список порожній';

  @override
  String get whitelistEmpty => 'Ваш білий список порожній';

  @override
  String get blacklistEmptyHelp =>
      'Додайте номери, повідомляючи про небажані дзвінки як про спам.';

  @override
  String get whitelistEmptyHelp =>
      'Додавайте номери, повідомляючи про заблоковані дзвінки як легітимні.';

  @override
  String get errorLoadingList => 'Помилка завантаження списку';

  @override
  String get numberRemovedFromList => 'Номер видалено';

  @override
  String get errorRemovingNumber => 'Помилка при видаленні номера';

  @override
  String get confirmRemoval => 'Підтвердити видалення';

  @override
  String confirmRemoveFromBlacklist(Object phone) {
    return 'Видалити $phone з чорного списку?';
  }

  @override
  String confirmRemoveFromWhitelist(Object phone) {
    return 'Видалити $phone з білого списку?';
  }

  @override
  String get remove => 'Видалити';

  @override
  String get retry => 'Спробуйте ще раз.';

  @override
  String get editComment => 'Редагувати коментар';

  @override
  String get commentLabel => 'Коментар';

  @override
  String get commentHint => 'Додайте примітку до цього номера';

  @override
  String get save => 'Зберегти';

  @override
  String get commentUpdated => 'Коментар оновлено';

  @override
  String get errorUpdatingComment => 'Помилка при оновленні коментаря';

  @override
  String get notificationsTitle => 'Сповіщення';

  @override
  String get notificationsDescription =>
      'Показувати сповіщення про відфільтровані дзвінки';

  @override
  String get appearance => 'Зовнішній вигляд';

  @override
  String get themeMode => 'Дизайн';

  @override
  String get themeModeDescription => 'Виберіть світлий або темний дизайн';

  @override
  String get themeModeSystem => 'Системний стандарт';

  @override
  String get themeModeLight => 'Світло';

  @override
  String get themeModeDark => 'Темнота.';

  @override
  String get experimentalFeatures => 'Експериментальні функції';

  @override
  String get answerbotFeature => 'Автовідповідач (Answerbot)';

  @override
  String get answerbotFeatureDescription =>
      'Експериментально: Керування автовідповідачем СПАМу для Fritz!Box у додатку';

  @override
  String get answerbotMenuTitle => 'Автовідповідач';

  @override
  String get answerbotMenuDescription => 'Керування автовідповідачем СПАМу';

  @override
  String potentialSpamLabel(String rating) {
    return 'Підозрілі: $rating';
  }

  @override
  String get statistics => 'Статистика';

  @override
  String get blockedCallsCount => 'Заблоковані дзвінки';

  @override
  String get suspiciousCallsCount => 'Підозрілі дзвінки';

  @override
  String get fritzboxTitle => 'Фріц! Коробка!';

  @override
  String get fritzboxConnected => 'Підключено та захищено';

  @override
  String get fritzboxConnectedPlain => 'Підключено';

  @override
  String get fritzboxOffline => 'Немає в наявності';

  @override
  String get fritzboxError => 'Помилка підключення';

  @override
  String get fritzboxNotConfiguredShort => 'Не налаштований.';

  @override
  String get fritzboxNotConfigured => 'Ніякого Фріца! Ящик не налаштований';

  @override
  String get fritzboxNotConfiguredDescription =>
      'Підключіть Fritz!Box, щоб бачити дзвінки зі стаціонарного телефону.';

  @override
  String get fritzboxConnect => 'Підключіть Fritz!Box';

  @override
  String get fritzboxDisconnect => 'Відключіть Fritz!Box';

  @override
  String get fritzboxDisconnectTitle => 'Від\'єднати коробку Фріца?';

  @override
  String get fritzboxDisconnectMessage =>
      'Збережені дзвінки та дані доступу видаляються.';

  @override
  String get fritzboxSyncNow => 'Синхронізуйте зараз';

  @override
  String get fritzboxSyncDescription => 'Отримання списку викликів з Fritz!';

  @override
  String get fritzboxLogKnownCallers => 'Реєструвати відомих абонентів';

  @override
  String get fritzboxLogKnownCallersDescription =>
      'Також відображати у списку дзвінків дзвінки з номерів із телефонної книги Fritz!Box';

  @override
  String get fritzboxCallFilter => 'Фільтрувати список дзвінків';

  @override
  String get fritzboxCallFilterAll => 'Усі дзвінки';

  @override
  String get fritzboxCallFilterTo => 'Дзвінки на';

  @override
  String get fritzboxCallFilterBy => 'Прийнято';

  @override
  String get fritzboxCallFilterMobile => 'Мобільний телефон';

  @override
  String get fritzboxCallFilterMissed => 'Пропущений';

  @override
  String get fritzboxCallFilterHint =>
      'Якщо в групі нічого не відмічено, відображаються всі дзвінки.';

  @override
  String get fritzboxCallFilterGone => 'Більше немає у Fritz!Box';

  @override
  String get fritzboxCallFilterRefused =>
      'Fritz!Box відмовився надати доступ до номерів та пристроїв.';

  @override
  String get fritzboxCallFilterFailed =>
      'Не вдалося отримати номери телефонів та пристрої Fritz!Box.';

  @override
  String get fritzboxCallFilterFallback =>
      'Пропонуються записи з попередніх дзвінків.';

  @override
  String get callListFiltered => 'Відфільтровані';

  @override
  String get callListChangeFilter => 'Змінити фільтр';

  @override
  String get callListNoMatchingCalls => 'Для цього фільтра немає дзвінків.';

  @override
  String fritzboxSyncComplete(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count нових викликів синхронізовано',
      one: 'Синхронізовано 1 новий дзвінок',
      zero: 'Нових дзвінків немає',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxSyncError => 'Помилка під час синхронізації';

  @override
  String get fritzboxVersion => 'Версія FRITZ!OS';

  @override
  String get fritzboxHost => 'Адреса';

  @override
  String get fritzboxCachedCalls => 'Збережені дзвінки';

  @override
  String get fritzboxLastSync => 'Остання синхронізація';

  @override
  String get fritzboxJustNow => 'Щойно';

  @override
  String fritzboxMinutesAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: 'До $count хвилин',
      one: '1 хвилину тому',
    );
    return '$_temp0';
  }

  @override
  String fritzboxHoursAgo(int count) {
    String _temp0 = intl.Intl.pluralLogic(
      count,
      locale: localeName,
      other: '$count годин тому',
      one: '1 годину тому',
    );
    return '$_temp0';
  }

  @override
  String get fritzboxWizardTitle => 'Підключіть Fritz!Box';

  @override
  String get fritzboxStepDetection => 'Знайди Фріц! Коробку';

  @override
  String get fritzboxStepDetectionSubtitle => 'Автоматичний пошук в мережі';

  @override
  String get fritzboxStepLogin => 'Увійдіть в систему';

  @override
  String get fritzboxStepLoginSubtitle => 'Введіть дані доступу';

  @override
  String get fritzboxSearching => 'Шукайте Фріц!Бокс...';

  @override
  String get fritzboxNotFound => 'Фріц! Скриньку не знайдено';

  @override
  String get fritzboxNotFoundDescription =>
      'Скриньку Fritz!Box не вдалося знайти автоматично. Будь ласка, введіть адресу вручну.';

  @override
  String get fritzboxHostLabel => 'Фріц! Адреса скриньки';

  @override
  String get fritzboxRetrySearch => 'Шукайте ще раз';

  @override
  String get fritzboxManualConnect => 'Підключіться';

  @override
  String get fritzboxEnterAddressManually => 'Ввести адресу вручну';

  @override
  String get fritzboxInvalidAddress =>
      'Неправильна адреса. Введіть IP-адресу або ім’я хосту.';

  @override
  String get fritzboxChooseDevice =>
      'Виявлено кілька пристроїв. Будь ласка, виберіть свій Fritz!Box.';

  @override
  String get localNetworkRationale =>
      'Щоб знайти Fritz!Box і встановити з ним зв’язок, PhoneBlock потребує доступу до вашої домашньої мережі.';

  @override
  String get localNetworkAllow => 'Дозволити доступ';

  @override
  String get localNetworkDenied => 'Доступ до домашньої мережі заборонено';

  @override
  String get localNetworkOpenSettings => 'Відкрити налаштування';

  @override
  String get fritzboxLoginDescription =>
      'Введіть дані доступу до Fritz!Box. Ви можете знайти їх в інтерфейсі користувача Fritz!Box в розділі Система > Користувач Fritz!Box.';

  @override
  String get fritzboxShowUsername => 'Введіть ім\'я користувача';

  @override
  String get fritzboxShowUsernameHint =>
      'Зазвичай використовується користувач за замовчуванням';

  @override
  String get fritzboxUsernameLabel => 'Ім\'я користувача';

  @override
  String get fritzboxPasswordLabel => 'Пароль';

  @override
  String get fritzboxCredentialsNote =>
      'Ваші дані доступу надійно зберігаються на вашому пристрої.';

  @override
  String get fritzboxTestAndSave => 'Тестування та збереження';

  @override
  String get fritzboxConnectionFailed =>
      'Не вдалося з\'єднатися. Будь ласка, перевірте дані доступу.';

  @override
  String get fritzboxFillAllFields => 'Будь ласка, заповніть усі поля.';

  @override
  String get fritzboxOfflineBanner =>
      'Скринька \"Фріц!\" недоступна - показати збережені дзвінки';

  @override
  String get sourceMobile => 'Мобільний';

  @override
  String get sourceFritzbox => 'Фріц! Коробка!';

  @override
  String get fritzboxStepBlocklist => 'Захист від спаму';

  @override
  String get fritzboxStepBlocklistSubtitle => 'Налаштування списку блоків';

  @override
  String get fritzboxBlocklistDescription =>
      'Виберіть, як ваш Fritz!Box повинен бути захищений від спам-дзвінків.';

  @override
  String get fritzboxCardDavTitle => 'Блок-лист CardDAV';

  @override
  String get fritzboxCardDavDescription =>
      'Fritz!Box синхронізує список блокування безпосередньо з PhoneBlock. Рекомендовано для FRITZ!OS 7.20+.';

  @override
  String get fritzboxSkipBlocklist => 'Зустрінемося пізніше.';

  @override
  String get fritzboxSkipBlocklistDescription =>
      'Захист від спаму можна активувати пізніше в налаштуваннях.';

  @override
  String get fritzboxVersionTooOldForCardDav =>
      'CardDAV потребує FRITZ!OS 7.20 або новішої версії. Ваш Fritz!Box має старішу версію.';

  @override
  String get fritzboxFinishSetup => 'Завершити налаштування';

  @override
  String get fritzboxPhoneBlockNotLoggedIn =>
      'Будь ласка, спочатку увійдіть до PhoneBlock.';

  @override
  String get fritzboxCannotGetUsername =>
      'Не вдалося отримати ім\'я користувача PhoneBlock.';

  @override
  String get fritzboxBlocklistConfigFailed =>
      'Не вдалося налаштувати список блокування.';

  @override
  String get fritzboxNeedsSettingsRight =>
      'Для цього користувачеві Fritz!Box необхідний дозвіл «Налаштування Fritz!Box».';

  @override
  String get fritzboxCardDavStatus => 'Статус CardDAV';

  @override
  String get fritzboxCardDavStatusSynced => 'Синхронізовано';

  @override
  String get fritzboxCardDavStatusPending => 'Очікується синхронізація';

  @override
  String get fritzboxCardDavStatusError => 'Помилка синхронізації';

  @override
  String get fritzboxCardDavStatusDisabled => 'Деактивовано';

  @override
  String get fritzboxCardDavNote =>
      'Fritz!Box синхронізує телефонну книгу один раз на добу опівночі.';

  @override
  String get fritzboxBlocklistMode => 'Режим захисту від спаму';

  @override
  String get fritzboxBlocklistModeCardDav =>
      'CardDAV (автоматична синхронізація)';

  @override
  String get fritzboxBlocklistModeNone => 'Не активовано';

  @override
  String get fritzboxEnableCardDav => 'Активувати CardDAV';

  @override
  String get fritzboxEnableCardDavDescription =>
      'Синхронізуйте список блокування спаму безпосередньо з Fritz!Box';

  @override
  String get fritzboxCardDavEnabled => 'Блокування CardDAV активовано';

  @override
  String get fritzboxDisableCardDav => 'Видалити список блокування';

  @override
  String get fritzboxDisableCardDavTitle => 'Видалити список блокування?';

  @override
  String get fritzboxDisableCardDavMessage =>
      'Список блокування видалено з Fritz!';

  @override
  String get fritzboxDisable => 'Видалити';

  @override
  String get fritzboxCardDavDisabled => 'Блокування видалено';

  @override
  String get fritzboxAnswerbotTitle => 'Автовідповідач';

  @override
  String get fritzboxAnswerbotActive => 'Автовідповідач активний';

  @override
  String get fritzboxAnswerbotPaused => 'Автовідповідач поставив на паузу';

  @override
  String get fritzboxAnswerbotNotRegistered => 'Автовідповідач не підключено';

  @override
  String get fritzboxAnswerbotEnabling => 'Увімкнути автовідповідач...';

  @override
  String get fritzboxAnswerbotDescription =>
      'Дзвінки зі спамом автоматично переадресовуються на автовідповідач PhoneBlock.';

  @override
  String get fritzboxEnableAnswerbot => 'Увімкнути автовідповідач';

  @override
  String get fritzboxEnableAnswerbotDescription =>
      'Автоматично відповідати на СПАМ-дзвінки автовідповідачем PhoneBlock';

  @override
  String get fritzboxDisableAnswerbot => 'Вимкнути автовідповідач';

  @override
  String get fritzboxDisableAnswerbotTitle => 'Видалити автовідповідач?';

  @override
  String get fritzboxDisableAnswerbotMessage =>
      'Автовідповідач PhoneBlock видаляється з Fritz!Box і деактивується на сервері.';

  @override
  String get fritzboxAnswerbotEnabled => 'Увімкнено автовідповідач';

  @override
  String get fritzboxAnswerbotDisabled => 'Автовідповідач вимкнено';

  @override
  String get fritzboxAnswerbotSetupFailed =>
      'Автовідповідач не вдалося налаштувати.';

  @override
  String get fritzboxAnswerbotStepCreating => 'Створити автовідповідач...';

  @override
  String get fritzboxAnswerbotStepDetecting => 'Перевірте зовнішній доступ...';

  @override
  String get fritzboxAnswerbotStepDynDns => 'Налаштування DynDNS...';

  @override
  String get fritzboxAnswerbotStepWaitingDynDns =>
      'Очікуємо на реєстрацію DynDNS...';

  @override
  String get fritzboxAnswerbotStepSip => 'Зареєструвати SIP-пристрій...';

  @override
  String get fritzboxAnswerbotStepInternetAccess =>
      'Активувати доступ до Інтернету...';

  @override
  String get fritzboxAnswerbotStepEnabling => 'Увімкнути автовідповідач...';

  @override
  String get fritzboxAnswerbotStepWaiting => 'Очікуємо на реєстрацію...';

  @override
  String get fritzboxAnswerbotSetupTitle => 'Налаштування автовідповідача';

  @override
  String get fritzboxAnswerbotSetupSuccess =>
      'Автовідповідач було успішно налаштовано і тепер він активний.';

  @override
  String fritzboxAnswerbotSetupErrorDetail(String error) {
    return 'Помилка: $error';
  }

  @override
  String get fritzboxAnswerbotStepSecondFactor =>
      'Будь ласка, підтвердьте доступ на вашому Fritz!Box...';

  @override
  String get fritzboxSecondFactorButton =>
      'Натисніть будь-яку кнопку на Fritz!Box';

  @override
  String fritzboxSecondFactorDtmf(String code) {
    return 'Або наберіть $code на підключеному телефоні';
  }

  @override
  String get fritzboxAnswerbotSettings => 'Налаштування автовідповідача';

  @override
  String get wildcardRulesHeader => 'Правила підстановки символів';

  @override
  String get blockedNumbersHeader => 'Заблоковані номери';

  @override
  String get addNumber => 'Додати номер';

  @override
  String get phoneNumberLabel => 'Номер телефону';

  @override
  String get wildcardToggle => 'Діапазон номерів блоків';

  @override
  String get wildcardOnlyBlacklist =>
      'Символ-замінник (*) можна використовувати лише у чорному списку.';

  @override
  String get wildcardHint =>
      'Блокує всі номери, що починаються з цього префікса';

  @override
  String get wildcardTooShort =>
      'Префікс повинен містити принаймні один код країни (наприклад, +43)';

  @override
  String get wildcardInvalidFormat =>
      'Неправильний формат номера. Будь ласка, використовуйте міжнародний код набору (наприклад, +43 або 0043).';

  @override
  String get wildcardDuplicate => 'Цей діапазон номерів вже заблоковано.';

  @override
  String get wildcardAdded => 'Діапазон номерів заблоковано';

  @override
  String get wildcardRemoved => 'Видалено правило підстановки символів';

  @override
  String get wildcardAddFailed =>
      'Не вдалося заблокувати діапазон номерів: PhoneBlock недоступний. Спробуйте ще раз пізніше.';

  @override
  String get wildcardRemoveFailed =>
      'Не вдалося видалити правило з підстановкою: PhoneBlock недоступний. Спробуйте ще раз пізніше.';

  @override
  String confirmRemoveWildcard(String prefix) {
    return 'Чи справді видалити правило підстановки $prefix*?';
  }

  @override
  String get numberAdded => 'Номер додано до чорного списку';

  @override
  String get addCommentWildcard => 'Додати коментар (необов\'язково)';

  @override
  String get commentHintWildcard => 'Чому ви блокуєте цей діапазон номерів?';

  @override
  String get next => 'Далі';

  @override
  String get add => 'Додати';

  @override
  String get onPersonalBlocklist => 'У вашому списку блокування';

  @override
  String get wildcardBlocked => 'Правило підстановки символів';

  @override
  String matchedWildcardFilter(String prefix) {
    return 'Фільтр: $prefix';
  }

  @override
  String get blocklistCache => 'Кеш блокчейну';

  @override
  String blocklistCachedEntries(int count) {
    return '$count чисел';
  }

  @override
  String blocklistLastSync(String time) {
    return 'Остання синхронізація';
  }

  @override
  String get blocklistLastSyncNever => 'Ніколи.';

  @override
  String blocklistLastSyncAgoDays(int count) {
    return 'перед $count <x2>count</x2';
  }

  @override
  String blocklistLastSyncAgoHours(int count) {
    return 'перед $count <x2>count</x2';
  }

  @override
  String blocklistLastSyncAgoMinutes(int count) {
    return 'перед $count <x2>count</x2';
  }

  @override
  String blocklistLastSyncAgoSeconds(int count) {
    return 'перед $count <x2>count</x2';
  }

  @override
  String get blocklistVersion => 'Версія';

  @override
  String get blocklistSyncNow => 'Синхронізуйте зараз';

  @override
  String get blocklistSyncing => 'Синхронізувати...';

  @override
  String get blocklistSyncSuccess => 'Синхронізація блокчейну успішна';

  @override
  String get blocklistSyncFailed => 'Не вдалося синхронізувати блокчейн';

  @override
  String personalizedAddedDate(String date) {
    return 'Додано: $date';
  }

  @override
  String get countryFilterTitle => 'Блокування дзвінків з-за кордону';

  @override
  String get countryFilterDescription =>
      'Пропускаються лише дзвінки з дозволених країн.';

  @override
  String get countryFilterOff => 'Вимкнено';

  @override
  String get allowedCountries => 'Дозволені країни';

  @override
  String get addCountry => 'Додати країну';

  @override
  String get searchCountry => 'Пошук країни або телефонного коду';

  @override
  String countrySharedCallingCode(String countries) {
    return 'Це також стосується $countries';
  }

  @override
  String get countryFilterKeepOne =>
      'Принаймні одна країна має залишатися дозволеною.';

  @override
  String get countryFilterBlocked => 'Фільтр за країною';

  @override
  String get blockHiddenNumbers => 'Блокувати дзвінки з прихованим номером';

  @override
  String get blockHiddenNumbersDescription =>
      'Дзвінки без передачі номера відхиляються.';

  @override
  String get hiddenNumber => 'Прихований номер';

  @override
  String get hiddenNumberBlocked => 'Анонімний';

  @override
  String get addContact => 'Створити контакт';

  @override
  String get addContactTitle => 'Створити контакт у Fritz!Box';

  @override
  String get addContactName => 'Ім\'я';

  @override
  String get addContactNameRequired => 'Будь ласка, введіть ім\'я.';

  @override
  String get addContactNumberType => 'Тип номера';

  @override
  String get numberTypeHome => 'Приватний';

  @override
  String get numberTypeMobile => 'Мобільний';

  @override
  String get numberTypeWork => 'Службовий';

  @override
  String get numberTypeFaxHome => 'Приватний факс';

  @override
  String get numberTypeFaxWork => 'Факс для ділових цілей';

  @override
  String get addContactVip => 'Важлива особа (VIP)';

  @override
  String get addContactPhonebook => 'Телефонна книга';

  @override
  String get addContactChangePhonebook => 'Змінити';

  @override
  String phonebookReadOnly(String name) {
    return '$name (синхронізовано, захищено від запису)';
  }

  @override
  String get addContactPickPhonebook =>
      'Будь ласка, виберіть телефонну книгу, до якої буде додано контакт.';

  @override
  String get addContactNotWritable =>
      'Ця телефонна книга синхронізована та захищена від запису. Будь ласка, виберіть іншу.';

  @override
  String get addContactPhonebookMoved =>
      'Збереженої телефонної книги більше немає. Будь ласка, наберіть номер ще раз.';

  @override
  String get addContactNoWritablePhonebook =>
      'Fritz!Box не має телефонної книги, до якої можна додавати контакти.';

  @override
  String get addContactPhonebooksUnreadable =>
      'Не вдалося прочитати телефонні книги Fritz!Box. Спробуйте ще раз пізніше.';

  @override
  String addContactError(String error) {
    return 'Не вдалося створити контакт: $error';
  }

  @override
  String contactAdded(String name) {
    return '$name було додано до телефонної книги Fritz!Box.';
  }

  @override
  String get fritzboxNotReachableForContact =>
      'Fritz!Box недоступний. Контакти для дзвінків через Fritz!Box можна створювати лише в домашній мережі.';

  @override
  String get noContactsApp =>
      'Не знайдено додатка «Контакти», за допомогою якого можна створити контакт.';
}
