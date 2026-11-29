import 'package:phoneblock_mobile/fritzbox/call_list_filter.dart';

/// The source of a call in the unified timeline.
enum CallSource {
  /// Call from mobile phone screening.
  mobile,

  /// Call from Fritz!Box call history.
  fritzbox,
}

/// Fritz!Box call type from the call list.
enum FritzBoxCallType {
  /// Incoming call.
  incoming(1),

  /// Missed call (no answer).
  missed(2),

  /// Outgoing call.
  outgoing(3),

  /// Active incoming call.
  activeIncoming(9),

  /// Rejected incoming call.
  rejected(10),

  /// Active outgoing call.
  activeOutgoing(11),

  /// Incoming call, handled by answering machine.
  tam(6);

  final int code;
  const FritzBoxCallType(this.code);

  static FritzBoxCallType fromCode(int code) {
    return FritzBoxCallType.values.firstWhere(
      (type) => type.code == code,
      orElse: () => FritzBoxCallType.missed,
    );
  }
}

/// Fritz!Box connection states.
enum FritzBoxConnectionState {
  /// No credentials stored.
  notConfigured,

  /// Configured but not on home network.
  offline,

  /// Connected and operational.
  connected,

  /// Connection error.
  error,

  /// Configured, but the app may not access the local network (Android 17,
  /// permission `ACCESS_LOCAL_NETWORK` missing, issue #660).
  noLocalNetworkAccess,
}

/// Blocklist sync mode for Fritz!Box integration.
enum BlocklistMode {
  /// No blocklist sync.
  none,

  /// Use app-managed blocklist (recommended).
  appManaged,

  /// Use CardDAV phonebook.
  cardDav,
}

/// Fritz!Box configuration stored in the database.
class FritzBoxConfig {
  final int id;
  final String? host;
  final String? fritzosVersion;
  final String? username;
  final String? password;
  final BlocklistMode blocklistMode;
  final bool answerbotEnabled;
  final int? answerbotId;
  /// Phone time of the last call list sync, for display only.
  final int? lastFetchTimestamp;

  /// Highest Fritz!Box call list ID completely handled by the call list sync
  /// (imported or deliberately skipped). Null before the first sync with ID
  /// tracking (fresh setup or upgrade from the time-based sync).
  final int? lastCallId;

  /// True: calls from callers with a Fritz!Box phonebook name are imported
  /// (shown with that name, not looked up at PhoneBlock). False: they are
  /// skipped. Defaults to true when not set.
  final bool logKnownCallers;

  /// Which calls the call list shows (issue #294); [CallListFilter.all] when
  /// not set.
  final CallListFilter callListFilter;
  final String? blocklistVersion;
  final String? phonebookId;

  /// ID of the Fritz!Box phonebook new contacts are written to (issue #831),
  /// null until the user picked one and a write to it succeeded.
  ///
  /// Phonebook IDs are reassigned when phonebooks are added or removed, so
  /// [contactPhonebookName] is stored alongside: a stored ID whose book now
  /// has another name is treated as gone.
  final int? contactPhonebookId;

  /// Name of the phonebook [contactPhonebookId] referred to when it was
  /// picked.
  final String? contactPhonebookName;
  final String? sipDeviceId;
  final String? sipUsername;
  final String? countryCode;
  final String? intlPrefix;
  final String? trunkPrefix;
  final int createdAt;
  final int updatedAt;

  FritzBoxConfig({
    this.id = 1,
    this.host,
    this.fritzosVersion,
    this.username,
    this.password,
    this.blocklistMode = BlocklistMode.none,
    this.answerbotEnabled = false,
    this.answerbotId,
    this.lastFetchTimestamp,
    this.lastCallId,
    this.logKnownCallers = true,
    this.callListFilter = CallListFilter.all,
    this.blocklistVersion,
    this.phonebookId,
    this.contactPhonebookId,
    this.contactPhonebookName,
    this.sipDeviceId,
    this.sipUsername,
    this.countryCode,
    this.intlPrefix,
    this.trunkPrefix,
    required this.createdAt,
    required this.updatedAt,
  });

  /// Creates a FritzBoxConfig from a database map.
  factory FritzBoxConfig.fromMap(Map<String, dynamic> map) {
    return FritzBoxConfig(
      id: map['id'] as int,
      host: map['host'] as String?,
      fritzosVersion: map['fritzos_version'] as String?,
      username: map['username'] as String?,
      password: map['password'] as String?,
      blocklistMode: _parseBlocklistMode(map['blocklist_mode'] as String?),
      answerbotEnabled: (map['answerbot_enabled'] as int?) == 1,
      answerbotId: map['answerbot_id'] as int?,
      lastFetchTimestamp: map['last_fetch_timestamp'] as int?,
      lastCallId: map['last_call_id'] as int?,
      // Missing value (NULL) means the default: on.
      logKnownCallers: (map['log_known_callers'] as int?) != 0,
      callListFilter:
          CallListFilter.decode(map['call_list_filter'] as String?),
      blocklistVersion: map['blocklist_version'] as String?,
      phonebookId: map['phonebook_id'] as String?,
      contactPhonebookId: map['contact_phonebook_id'] as int?,
      contactPhonebookName: map['contact_phonebook_name'] as String?,
      sipDeviceId: map['sip_device_id'] as String?,
      sipUsername: map['sip_username'] as String?,
      countryCode: map['country_code'] as String?,
      intlPrefix: map['intl_prefix'] as String?,
      trunkPrefix: map['trunk_prefix'] as String?,
      createdAt: map['created_at'] as int,
      updatedAt: map['updated_at'] as int,
    );
  }

  /// Converts to a database map.
  Map<String, dynamic> toMap() {
    return {
      'id': id,
      'host': host,
      'fritzos_version': fritzosVersion,
      'username': username,
      'password': password,
      'blocklist_mode': blocklistMode.name,
      'answerbot_enabled': answerbotEnabled ? 1 : 0,
      'answerbot_id': answerbotId,
      'last_fetch_timestamp': lastFetchTimestamp,
      'last_call_id': lastCallId,
      'log_known_callers': logKnownCallers ? 1 : 0,
      'call_list_filter': callListFilter.encode(),
      'blocklist_version': blocklistVersion,
      'phonebook_id': phonebookId,
      'contact_phonebook_id': contactPhonebookId,
      'contact_phonebook_name': contactPhonebookName,
      'sip_device_id': sipDeviceId,
      'sip_username': sipUsername,
      'country_code': countryCode,
      'intl_prefix': intlPrefix,
      'trunk_prefix': trunkPrefix,
      'created_at': createdAt,
      'updated_at': updatedAt,
    };
  }

  /// Creates a copy with modified fields.
  FritzBoxConfig copyWith({
    int? id,
    String? host,
    String? fritzosVersion,
    String? username,
    String? password,
    BlocklistMode? blocklistMode,
    bool? answerbotEnabled,
    int? answerbotId,
    int? lastFetchTimestamp,
    int? lastCallId,
    bool? logKnownCallers,
    CallListFilter? callListFilter,
    String? blocklistVersion,
    String? phonebookId,
    int? contactPhonebookId,
    String? contactPhonebookName,
    String? sipDeviceId,
    String? sipUsername,
    String? countryCode,
    String? intlPrefix,
    String? trunkPrefix,
    int? createdAt,
    int? updatedAt,
  }) {
    return FritzBoxConfig(
      id: id ?? this.id,
      host: host ?? this.host,
      fritzosVersion: fritzosVersion ?? this.fritzosVersion,
      username: username ?? this.username,
      password: password ?? this.password,
      blocklistMode: blocklistMode ?? this.blocklistMode,
      answerbotEnabled: answerbotEnabled ?? this.answerbotEnabled,
      answerbotId: answerbotId ?? this.answerbotId,
      lastFetchTimestamp: lastFetchTimestamp ?? this.lastFetchTimestamp,
      lastCallId: lastCallId ?? this.lastCallId,
      logKnownCallers: logKnownCallers ?? this.logKnownCallers,
      callListFilter: callListFilter ?? this.callListFilter,
      blocklistVersion: blocklistVersion ?? this.blocklistVersion,
      phonebookId: phonebookId ?? this.phonebookId,
      contactPhonebookId: contactPhonebookId ?? this.contactPhonebookId,
      contactPhonebookName: contactPhonebookName ?? this.contactPhonebookName,
      sipDeviceId: sipDeviceId ?? this.sipDeviceId,
      sipUsername: sipUsername ?? this.sipUsername,
      countryCode: countryCode ?? this.countryCode,
      intlPrefix: intlPrefix ?? this.intlPrefix,
      trunkPrefix: trunkPrefix ?? this.trunkPrefix,
      createdAt: createdAt ?? this.createdAt,
      updatedAt: updatedAt ?? this.updatedAt,
    );
  }

  /// Returns true if the config has valid credentials.
  bool get hasCredentials => host != null && username != null && password != null;

  static BlocklistMode _parseBlocklistMode(String? mode) {
    if (mode == null) return BlocklistMode.none;
    return BlocklistMode.values.firstWhere(
      (m) => m.name == mode,
      orElse: () => BlocklistMode.none,
    );
  }
}

/// Device information from Fritz!Box discovery.
class FritzBoxDeviceInfo {
  final String host;
  final String? modelName;
  final String? fritzosVersion;
  final String? serialNumber;

  FritzBoxDeviceInfo({
    required this.host,
    this.modelName,
    this.fritzosVersion,
    this.serialNumber,
  });

  /// Returns a display string for this device.
  String get displayName {
    if (modelName != null) {
      return '$modelName (${fritzosVersion ?? host})';
    }
    return host;
  }
}
