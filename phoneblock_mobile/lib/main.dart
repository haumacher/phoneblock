import 'dart:async';
import 'dart:convert';
import 'dart:ui';

import 'package:flutter/foundation.dart';
import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_localizations/flutter_localizations.dart';
import 'package:go_router/go_router.dart';
import 'package:intl/intl.dart';
import 'package:jsontool/jsontool.dart';
import 'package:phoneblock_mobile/state.dart';
import 'package:phoneblock_mobile/storage.dart';
import 'package:phoneblock_mobile/api.dart' as api;
import 'package:url_launcher/url_launcher.dart';
import 'package:http/http.dart' as http;
import 'package:webview_flutter/webview_flutter.dart';
import 'package:package_info_plus/package_info_plus.dart';
import 'package:device_info_plus/device_info_plus.dart';
import 'package:device_region/device_region.dart';
import 'package:receive_sharing_intent/receive_sharing_intent.dart';
import 'package:shared_preferences/shared_preferences.dart';
import 'package:workmanager/workmanager.dart';
import 'package:phoneblock_mobile/blocklist_sync_service.dart';
import 'package:phoneblock_mobile/sync_catch_up.dart';
import 'package:phoneblock_mobile/wildcard_sync_service.dart';
import 'package:phoneblock_mobile/wildcard_edit.dart';
import 'package:phoneblock_mobile/logging/app_logger.dart';
import 'package:phoneblock_mobile/logging/crash_handler.dart';
import 'package:phoneblock_mobile/logging/log_viewer_screen.dart';
import 'package:phoneblock_mobile/mailbox_forwarding_screen.dart';
import 'package:phoneblock_mobile/country_filter.dart';
import 'package:phoneblock_mobile/number_input.dart';
import 'package:phoneblock_mobile/unknown_call_actions.dart';
import 'package:phoneblock_shared/phoneblock_shared.dart';
import 'package:phoneblock_mobile/fritzbox/call_list_filter.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_contact.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_models.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_service.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_status.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_storage.dart';
import 'package:phoneblock_mobile/fritzbox/screens/add_contact_dialog.dart';
import 'package:phoneblock_mobile/fritzbox/screens/call_list_filter_screen.dart';
import 'package:phoneblock_mobile/fritzbox/screens/fritzbox_settings.dart';
import 'l10n/app_localizations.dart';
import 'l10n/l10n_extensions.dart';

const String contextPath = kDebugMode ? "/pb-test" : "/phoneblock";
const String pbBaseUrl = 'https://phoneblock.net$contextPath';
const String pbApiTest = '$pbBaseUrl/api/test';

/// Gets the device name for use in the token label.
/// Returns a formatted string like "Samsung Galaxy S21" or "Google Pixel 6".
Future<String> _getDeviceName() async {
  final deviceInfo = DeviceInfoPlugin();
  try {
    final androidInfo = await deviceInfo.androidInfo;
    // Try to build a user-friendly device name
    final manufacturer = androidInfo.manufacturer;
    final model = androidInfo.model;

    // Capitalize manufacturer name
    final capitalizedManufacturer = manufacturer.isNotEmpty
        ? manufacturer[0].toUpperCase() + manufacturer.substring(1)
        : manufacturer;

    // If model already contains manufacturer, don't duplicate
    if (model.toLowerCase().startsWith(manufacturer.toLowerCase())) {
      return model;
    }

    return '$capitalizedManufacturer $model';
  } catch (e) {
    return 'Android Device';
  }
}

/// Gets the device's locale as a language tag string.
/// Returns a language tag like "de-DE", "en-US", etc.
///
/// This is suitable for use in the Accept-Language HTTP header.
String getDeviceLocale() {
  final locale = PlatformDispatcher.instance.locale;
  final languageTag = locale.toLanguageTag(); // e.g., "de-DE", "en-US"
  return languageTag;
}

/// Gets the device's locale information including language tag and country code.
/// Returns a map with 'lang' (e.g., "de-DE", "en-US") and 'countryCode' (e.g., "DE", "US").
///
/// Uses the device's SIM country code (from TelephonyManager), which is more accurate
/// than the locale country code since it reflects the actual network operator.
/// The server will convert the country code to the appropriate dial prefix.
/// If country code cannot be determined, it is omitted from the result.
///
/// This is used for syncing account settings with the PhoneBlock server.
Future<Map<String, String>> getDeviceLocaleSettings() async {
  try {
    final languageTag = getDeviceLocale();

    final result = <String, String>{
      'lang': languageTag,
    };

    // Get SIM country code from the telephony manager (more accurate than locale)
    try {
      final simCountryCode = await DeviceRegion.getSIMCountryCode();
      if (simCountryCode != null && simCountryCode.isNotEmpty) {
        // Send country code to server, which will convert to dial prefix
        result['countryCode'] = simCountryCode.toUpperCase();
        AppLogger.instance.info('app', 'SIM country code: $simCountryCode');
      } else {
        AppLogger.instance.info('app', 'SIM country code not available (possibly simulator or no SIM)');
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Could not get SIM country code', e, s);
    }

    return result;
  } catch (e, s) {
    AppLogger.instance.error('api', 'Error getting device locale settings', e, s);
    // Return default values on error
    return {'lang': 'en'};
  }
}

/// Updates user account settings on the server with device locale information.
/// This is called during initial setup to configure the user's language and country preferences.
/// Errors are logged but do not block the setup flow.
Future<void> updateAccountSettings(String authToken, Map<String, String> settings) async {
  try {
    final url = '$pbBaseUrl/api/account';
    AppLogger.instance.info('api', 'PUT $url');
    final response = await http.put(
      Uri.parse(url),
      headers: {
        'Authorization': 'Bearer $authToken',
        'Content-Type': 'application/json; charset=UTF-8',
      },
      body: jsonEncode(settings),
    );

    if (response.statusCode == 200) {
      AppLogger.instance.info('api', 'PUT $url -> ${response.statusCode}');
      AppLogger.instance.info('api', 'Account settings updated successfully: $settings');
    } else {
      AppLogger.instance.error('api', 'Failed to update account settings: ${response.statusCode} - ${response.body}');
    }
  } catch (e, s) {
    AppLogger.instance.error('api', 'PUT $pbBaseUrl/api/account failed', e, s);
    // Log error but don't block setup flow
  }
}

/// Account settings returned from the PhoneBlock API.
class AccountSettings {
  /// The user's login name (used for CardDAV URL construction).
  final String? login;

  /// The user's preferred language tag.
  final String? lang;

  /// The user's country dial prefix.
  final String? dialPrefix;

  /// The user's display name.
  final String? displayName;

  /// The user's email address.
  final String? email;

  AccountSettings({
    this.login,
    this.lang,
    this.dialPrefix,
    this.displayName,
    this.email,
  });

  factory AccountSettings.fromJson(Map<String, dynamic> json) {
    return AccountSettings(
      login: json['login'] as String?,
      lang: json['lang'] as String?,
      dialPrefix: json['dialPrefix'] as String?,
      displayName: json['displayName'] as String?,
      email: json['email'] as String?,
    );
  }
}

/// Fetches user account settings from the server.
/// Returns null if the request fails.
Future<AccountSettings?> fetchAccountSettings(String authToken) async {
  try {
    final url = '$pbBaseUrl/api/account';
    AppLogger.instance.info('api', 'GET $url');
    final response = await http.get(
      Uri.parse(url),
      headers: {
        'Authorization': 'Bearer $authToken',
        'User-Agent': 'PhoneBlockMobile/$appVersion',
      },
    );

    if (response.statusCode == 200) {
      AppLogger.instance.info('api', 'GET $url -> ${response.statusCode}');
      final data = jsonDecode(response.body) as Map<String, dynamic>;
      return AccountSettings.fromJson(data);
    } else {
      AppLogger.instance.error('api', 'Failed to fetch account settings: ${response.statusCode}');
      return null;
    }
  } catch (e, s) {
    AppLogger.instance.error('api', 'GET $pbBaseUrl/api/account failed', e, s);
    return null;
  }
}

/// Builds the PhoneBlock login URL with device-specific token label parameter.
Future<String> _getPhoneBlockLoginUrl() async {
  final deviceName = await _getDeviceName();
  final tokenLabel = Uri.encodeComponent('PhoneBlock Mobile on $deviceName');
  return '$pbBaseUrl/mobile/login?tokenLabel=$tokenLabel';
}

/// Builds a PhoneBlock URL with authentication token parameter if available.
/// This allows opening PhoneBlock pages in external browser with automatic login.
/// If no token is available, returns the plain URL.
Future<String> buildPhoneBlockUrlWithToken(String path) async {
  String? authToken = await getAuthToken();
  if (authToken == null) {
    return '$pbBaseUrl$path';
  }

  final encodedToken = Uri.encodeComponent(authToken);
  final separator = path.contains('?') ? '&' : '?';
  return '$pbBaseUrl$path${separator}token=$encodedToken';
}

/// Retention period constant for infinite retention (keep all calls)
const int retentionInfinite = -1;

/// Default retention period in days (3 days for privacy)
const int retentionDefault = 3;

const platform = MethodChannel('de.haumacher.phoneblock_mobile/call_checker');

/// Global stream controller to broadcast when new calls are screened.
/// This allows the UI to react to new screening results in real-time.
final callScreenedStreamController = StreamController<ScreenedCall>.broadcast();

/// Tracks call IDs that are considered "new" (not yet seen by user).
/// Calls are added when synced from background or received while app is open.
/// Calls are removed when user taps on them.
final Set<int> newCallIds = {};

/// Global app version string, initialized at startup from package info.
late String appVersion;

/// Stream subscription for sharing intents (warm start).
StreamSubscription<List<SharedMediaFile>>? _sharingIntentSubscription;

/// Stores shared phone number from cold start for later processing.
String? _pendingSharedNumber;

/// Extracts phone numbers from shared text.
/// Supports formats: +49 123 456789, (123) 456-7890, 1234567890, etc.
/// Returns first valid number found, or null if none.
String? extractPhoneNumber(String text) {
  final cleaned = text.trim();

  // Patterns for international, formatted, and plain phone numbers
  final patterns = [
    RegExp(r'\+[\d\s\-()]{7,}'), // International with +
    RegExp(r'\([\d]{2,}\)[\d\s\-]{6,}'), // Area code in parentheses
    RegExp(r'[\d]{2,}[\s\-][\d]{2,}[\s\-][\d]{4,}'), // Separated format
    RegExp(r'\b[\d]{10,}\b'), // Plain 10+ digits
  ];

  for (final pattern in patterns) {
    final match = pattern.firstMatch(cleaned);
    if (match != null) {
      return match.group(0);
    }
  }

  // Fallback: if mostly digits with formatting, use cleaned text
  final digitsOnly = cleaned.replaceAll(RegExp(r'[^\d+]'), '');
  if (digitsOnly.length >= 7) {
    return cleaned;
  }

  return null;
}

/// Handles shared phone numbers by storing them for lookup after auth check.
Future<void> handleSharedPhoneNumber(String? sharedText) async {
  if (sharedText == null || sharedText.isEmpty) return;

  AppLogger.instance.info('app', 'Received shared text: $sharedText');

  final phoneNumber = extractPhoneNumber(sharedText);
  if (phoneNumber == null) {
    AppLogger.instance.info('app', 'No valid phone number found');
    return;
  }

  AppLogger.instance.info('app', 'Extracted phone number: $phoneNumber');

  // Store for processing in MainScreen after auth check
  _pendingSharedNumber = phoneNumber;
}

/// Gets the configured retention period in days.
/// Returns the retention period from SharedPreferences, or the default value if not set.
Future<int> getRetentionDays() async {
  return await platform.invokeMethod<int>("getRetentionDays") ?? retentionDefault;
}

/// Gets the theme mode preference.
/// Returns 'system', 'light', or 'dark'. Defaults to 'system' if not set.
Future<String> getThemeMode() async {
  return await platform.invokeMethod<String>("getThemeMode") ?? 'system';
}

/// Sets the theme mode preference.
/// Valid values are 'system', 'light', or 'dark'.
Future<void> setThemeMode(String mode) async {
  await platform.invokeMethod("setThemeMode", mode);
}

/// Gets the total count of blocked calls.
Future<int> getBlockedCallsCount() async {
  return await platform.invokeMethod<int>("getBlockedCallsCount") ?? 0;
}

/// Gets the total count of suspicious calls (had votes but below threshold).
Future<int> getSuspiciousCallsCount() async {
  return await platform.invokeMethod<int>("getInspectedSuspiciousCount") ?? 0;
}

/// Makes an HTTP GET request to the PhoneBlock API with proper User-Agent header.
/// Includes the Authorization header if a token is provided.
Future<http.Response> callPhoneBlockApi(String url, {String? authToken}) async {
  final headers = <String, String>{
    "User-Agent": "PhoneBlockMobile/$appVersion",
  };

  if (authToken != null) {
    headers["Authorization"] = "Bearer $authToken";
  }

  AppLogger.instance.info('api', 'GET $url');
  final response = await http.get(Uri.parse(url), headers: headers);
  AppLogger.instance.info('api', 'GET $url -> ${response.statusCode}');
  return response;
}

/// Fetches the user's blacklist from the PhoneBlock API.
/// Returns a NumberList containing all phone numbers the user has explicitly blocked.
/// Requires authentication via [authToken].
Future<api.NumberList?> fetchBlacklist(String authToken) async {
  try {
    final response = await callPhoneBlockApi('$pbBaseUrl/api/blacklist', authToken: authToken);

    if (response.statusCode == 200) {
      return api.NumberList.fromString(response.body);
    } else {
      AppLogger.instance.error('api', 'Failed to fetch blacklist: ${response.statusCode} - ${response.body}');
      return null;
    }
  } catch (e, s) {
    AppLogger.instance.error('api', 'Error fetching blacklist', e, s);
    return null;
  }
}

/// Fetches the user's whitelist (legitimate numbers) from the PhoneBlock API.
/// Returns a NumberList containing all phone numbers the user has explicitly marked as legitimate.
/// Requires authentication via [authToken].
Future<api.NumberList?> fetchWhitelist(String authToken) async {
  try {
    final response = await callPhoneBlockApi('$pbBaseUrl/api/whitelist', authToken: authToken);

    if (response.statusCode == 200) {
      return api.NumberList.fromString(response.body);
    } else {
      AppLogger.instance.error('api', 'Failed to fetch whitelist: ${response.statusCode} - ${response.body}');
      return null;
    }
  } catch (e, s) {
    AppLogger.instance.error('api', 'Error fetching whitelist', e, s);
    return null;
  }
}

/// Removes a phone number from the user's blacklist.
/// Returns true if the removal was successful, false otherwise.
/// Requires authentication via [authToken].
Future<bool> removeFromBlacklist(String phone, String authToken) async {
  try {
    final headers = <String, String>{
      "User-Agent": "PhoneBlockMobile/$appVersion",
      "Authorization": "Bearer $authToken",
    };

    final url = '$pbBaseUrl/api/blacklist/$phone';
    AppLogger.instance.info('api', 'DELETE $url');
    final response = await http.delete(
      Uri.parse(url),
      headers: headers,
    );

    AppLogger.instance.info('api', 'DELETE $url -> ${response.statusCode}');
    if (response.statusCode == 204) {
      return true;
    } else {
      AppLogger.instance.error('api', 'Failed to remove from blacklist: ${response.statusCode} - ${response.body}');
      return false;
    }
  } catch (e, s) {
    AppLogger.instance.error('api', 'DELETE $pbBaseUrl/api/blacklist/$phone failed', e, s);
    return false;
  }
}

/// Removes a phone number from the user's whitelist.
/// Returns true if the removal was successful, false otherwise.
/// Requires authentication via [authToken].
Future<bool> removeFromWhitelist(String phone, String authToken) async {
  try {
    final headers = <String, String>{
      "User-Agent": "PhoneBlockMobile/$appVersion",
      "Authorization": "Bearer $authToken",
    };

    final response = await http.delete(
      Uri.parse('$pbBaseUrl/api/whitelist/$phone'),
      headers: headers,
    );

    if (response.statusCode == 204) {
      return true;
    } else {
      AppLogger.instance.error('api', 'Failed to remove from whitelist: ${response.statusCode} - ${response.body}');
      return false;
    }
  } catch (e, s) {
    AppLogger.instance.error('api', 'Error removing from whitelist', e, s);
    return false;
  }
}

/// Updates the comment for a phone number in the user's personalized list.
/// Returns true if the update was successful, false otherwise.
/// Requires authentication via [authToken].
Future<bool> _updatePersonalizedComment(PersonalizedListType listType, String phone, String comment, String authToken) async {
  try {
    final listName = listType.name; // 'blacklist' or 'whitelist'

    final headers = <String, String>{
      "User-Agent": "PhoneBlockMobile/$appVersion",
      "Authorization": "Bearer $authToken",
      "Content-Type": "application/json; charset=UTF-8",
    };

    final body = json.encode({
      "phone": phone,
      "comment": comment,
    });

    final response = await http.put(
      Uri.parse('$pbBaseUrl/api/$listName/$phone'),
      headers: headers,
      body: body,
    );

    if (response.statusCode == 204) {
      return true;
    } else {
      AppLogger.instance.error('api', 'Failed to update $listName comment: ${response.statusCode} - ${response.body}');
      return false;
    }
  } catch (e, s) {
    AppLogger.instance.error('api', 'Error updating ${listType.name} comment', e, s);
    return false;
  }
}

/// Updates the comment for a phone number in the user's blacklist.
/// Returns true if the update was successful, false otherwise.
/// Requires authentication via [authToken].
Future<bool> updateBlacklistComment(String phone, String comment, String authToken) async {
  return _updatePersonalizedComment(PersonalizedListType.blacklist, phone, comment, authToken);
}

/// Updates the comment for a phone number in the user's whitelist.
/// Returns true if the update was successful, false otherwise.
/// Requires authentication via [authToken].
Future<bool> updateWhitelistComment(String phone, String comment, String authToken) async {
  return _updatePersonalizedComment(PersonalizedListType.whitelist, phone, comment, authToken);
}

/// Adds a personal wildcard-prefix block to the server (#377).
///
/// The [prefix] is sent in international format with `wildcard: true`; the server creates the
/// rule without casting a community vote. Returns true on success (HTTP 204).
/// Requires authentication via [authToken].
Future<bool> addWildcardToServer(String prefix, String authToken) async {
  try {
    final headers = <String, String>{
      "User-Agent": "PhoneBlockMobile/$appVersion",
      "Authorization": "Bearer $authToken",
      "Content-Type": "application/json; charset=UTF-8",
    };

    final body = json.encode({"phone": prefix, "wildcard": true});
    final url = '$pbBaseUrl/api/blacklist/$prefix';
    AppLogger.instance.info('api', 'PUT $url (wildcard)');
    final response = await http.put(Uri.parse(url), headers: headers, body: body);

    if (response.statusCode == 204) {
      return true;
    }
    AppLogger.instance.error('api', 'Failed to add wildcard: ${response.statusCode} - ${response.body}');
    return false;
  } catch (e, s) {
    AppLogger.instance.error('api', 'Error adding wildcard to server', e, s);
    return false;
  }
}

/// Removes a personal wildcard-prefix block from the server (#377).
///
/// Distinguishes a rule the server no longer has from a failed request (#809), see
/// [classifyWildcardRemoveResponse]. Requires authentication via [authToken].
Future<WildcardRemoveResult> removeWildcardFromServer(String prefix, String authToken) async {
  try {
    final headers = <String, String>{
      "User-Agent": "PhoneBlockMobile/$appVersion",
      "Authorization": "Bearer $authToken",
    };

    final url = '$pbBaseUrl/api/blacklist/$prefix?wildcard=true';
    AppLogger.instance.info('api', 'DELETE $url');
    final response = await http.delete(Uri.parse(url), headers: headers);

    final result = classifyWildcardRemoveResponse(response.statusCode, response.body);
    switch (result) {
      case WildcardRemoveResult.removed:
        break;
      case WildcardRemoveResult.notFound:
        AppLogger.instance.info('api', 'Wildcard $prefix already gone on the server');
      case WildcardRemoveResult.failed:
        AppLogger.instance.error('api', 'Failed to remove wildcard: ${response.statusCode} - ${response.body}');
    }
    return result;
  } catch (e, s) {
    AppLogger.instance.error('api', 'Error removing wildcard from server', e, s);
    return WildcardRemoveResult.failed;
  }
}

/// WorkManager background task callback.
///
/// Must be a top-level function. Called by Android WorkManager when
/// a scheduled background task fires.
@pragma('vm:entry-point')
void callbackDispatcher() {
  Workmanager().executeTask((task, inputData) async {
    WidgetsFlutterBinding.ensureInitialized();
    await AppLogger.instance.init();
    AppLogger.instance.info('app', 'workmanager task=$task started');
    try {
      if (task == 'blocklistSync') {
        final packageInfo = await PackageInfo.fromPlatform();
        appVersion = packageInfo.version;
        // Syncs the community blocklist and the personal wildcard rules. Always report success:
        // false maps to Result.retry, and WorkManager's backoff then re-runs the expensive
        // `?since=` query again and again (#388). The next periodic run retries anyway.
        final success = await BlocklistSyncService.instance.sync();
        final version = (await ScreenedCallsDatabase.instance.getBlocklistSyncInfo())['version'];
        if (success) {
          AppLogger.instance.info('app', 'workmanager task=$task finished: success, version=$version');
        } else {
          AppLogger.instance.warn('app', 'workmanager task=$task finished: sync failed, version=$version, retrying with the next periodic run');
        }
        return true;
      }
      return true;
    } catch (e, s) {
      AppLogger.instance.error('app', 'workmanager task=$task crashed', e, s);
      rethrow;
    }
  });
}

Future<void> main() async {
  runZonedGuarded(() async {
  WidgetsFlutterBinding.ensureInitialized();
  await AppLogger.instance.init();
  CrashHandler.install();

  await Workmanager().initialize(callbackDispatcher);

  // Initialize app version from package info
  final packageInfo = await PackageInfo.fromPlatform();
  appVersion = packageInfo.version;

  // Store app version in SharedPreferences for native code to use in User-Agent
  platform.invokeMethod("setAppVersion", appVersion);

  // Set up listener for screening results from CallChecker
  platform.setMethodCallHandler((call) async {
    if (call.method == 'onCallScreened') {
      final args = call.arguments as Map;

      // Store the screened call in database
      final screenedCall = ScreenedCall(
        phoneNumber: args['phoneNumber'] as String,
        timestamp: DateTime.fromMillisecondsSinceEpoch(args['timestamp'] as int),
        wasBlocked: args['wasBlocked'] as bool,
        votes: 0,
      ).copyWithApiResponse(args);

      final insertedCall = await ScreenedCallsDatabase.instance.insertScreenedCall(screenedCall);

      // Track as new call
      if (insertedCall.id != null) {
        newCallIds.add(insertedCall.id!);
      }

      // Clean up old calls based on retention period when a new call arrives
      final retentionDays = await getRetentionDays();
      await ScreenedCallsDatabase.instance.deleteOldScreenedCalls(retentionDays);

      // Notify any listeners (e.g., MainScreen) about the new call
      callScreenedStreamController.add(insertedCall);

      AppLogger.instance.info('calls', 'Screened call saved: ${screenedCall.phoneNumber} (blocked: ${screenedCall.wasBlocked}, votes: ${screenedCall.votes}, rangeVotes: ${screenedCall.votesWildcard}, rating: ${screenedCall.rating})');
    }
  });

  // Sync any stored screening results from SharedPreferences to database
  // This handles calls that were screened while the app was not running
  await syncStoredScreeningResults();

  // Set the query URL on every startup to ensure it's updated after app updates
  final queryUrl = '$pbBaseUrl/api/check?sha1={sha1}&format=json';
  platform.invokeMethod("setQueryUrl", queryUrl);

  // Clean up old screened calls based on retention period
  // (This includes both mobile and Fritz!Box calls in the unified table)
  final retentionDays = await getRetentionDays();
  await ScreenedCallsDatabase.instance.deleteOldScreenedCalls(retentionDays);

  // Set up auth provider for shared answerbot components
  setAuthProvider(getAuthToken);

  runApp(const PhoneBlockApp());
  }, AppLogger.instance.logZoneError);
}

/// Main application widget with theme support.
class PhoneBlockApp extends StatefulWidget {
  const PhoneBlockApp({super.key});

  @override
  State<PhoneBlockApp> createState() => _PhoneBlockAppState();
}

class _PhoneBlockAppState extends State<PhoneBlockApp> {
  ThemeMode _themeMode = ThemeMode.system;

  /// Catches up on the blocklist sync when the app returns to the foreground (#503); the cold
  /// start is handled by [AppLauncher].
  late final AppLifecycleListener _lifecycleListener;

  @override
  void initState() {
    super.initState();
    _lifecycleListener = AppLifecycleListener(
      onResume: () => SyncCatchUp.instance.check('resume'),
    );
    _loadThemeMode();
    _initSharingIntent();
  }

  /// Initializes sharing intent listener for warm starts.
  void _initSharingIntent() {
    _sharingIntentSubscription = ReceiveSharingIntent.instance.getMediaStream().listen(
      (List<SharedMediaFile> value) {
        if (value.isEmpty) return;

        final sharedFile = value.first;
        if (sharedFile.type == SharedMediaType.text) {
          handleSharedPhoneNumber(sharedFile.path); // path contains text
          ReceiveSharingIntent.instance.reset();
        }
      },
      onError: (err) {
        AppLogger.instance.error('app', 'Error receiving sharing intent', err);
      },
    );
  }

  @override
  void dispose() {
    _lifecycleListener.dispose();
    _sharingIntentSubscription?.cancel();
    super.dispose();
  }

  /// Loads the theme mode from preferences.
  Future<void> _loadThemeMode() async {
    final mode = await getThemeMode();
    if (!mounted) return;
    setState(() {
      _themeMode = _themeModeFromString(mode);
    });
  }

  /// Updates the theme mode and saves it to preferences.
  Future<void> updateThemeMode(String mode) async {
    await setThemeMode(mode);
    if (!mounted) return;
    setState(() {
      _themeMode = _themeModeFromString(mode);
    });
  }

  /// Converts string to ThemeMode enum.
  ThemeMode _themeModeFromString(String mode) {
    switch (mode) {
      case 'light':
        return ThemeMode.light;
      case 'dark':
        return ThemeMode.dark;
      default:
        return ThemeMode.system;
    }
  }

  @override
  Widget build(BuildContext context) {
    return MaterialApp.router(
      routerConfig: router,
      localizationsDelegates: const [
        AppLocalizations.delegate,
        answerbotLocalizationsDelegate,
        GlobalMaterialLocalizations.delegate,
        GlobalWidgetsLocalizations.delegate,
        GlobalCupertinoLocalizations.delegate,
      ],
      supportedLocales: const [
        Locale('de'),
        Locale('en'),
      ],
      themeMode: _themeMode,
      theme: ThemeData(
        useMaterial3: true,
        colorScheme: ColorScheme.fromSeed(
          seedColor: const Color.fromARGB(255, 0, 209, 178),
          brightness: Brightness.light,
        ),
        appBarTheme: const AppBarTheme(
          backgroundColor: Color.fromARGB(255, 0, 209, 178),
          foregroundColor: Colors.white,
        ),
      ),
      darkTheme: ThemeData(
        useMaterial3: true,
        colorScheme: ColorScheme.fromSeed(
          seedColor: const Color.fromARGB(255, 0, 209, 178),
          brightness: Brightness.dark,
        ),
      ),
    );
  }
}

/// Whether calls with a withheld or missing number are blocked (#806), off by default. Stored
/// natively, where `CallChecker` reads it.
Future<bool> loadBlockHiddenNumbers() async =>
    await platform.invokeMethod<bool>('getBlockHiddenNumbers') ?? false;

/// Stores whether calls with a withheld or missing number are blocked (#806).
Future<void> saveBlockHiddenNumbers(bool value) =>
    platform.invokeMethod('setBlockHiddenNumbers', value);

/// Syncs screening results stored in SharedPreferences to the SQLite database.
/// This is necessary because CallChecker can screen calls even when the Flutter
/// app is not running, storing results in SharedPreferences for later sync.
Future<void> syncStoredScreeningResults() async {
  try {
    // Get all stored screening results from native side
    final storedCalls = await platform.invokeMethod('getStoredScreeningResults');

    if (storedCalls != null && storedCalls is List) {
      for (var callData in storedCalls) {
        final data = callData as Map;

        final screenedCall = ScreenedCall(
          phoneNumber: data['phoneNumber'] as String,
          timestamp: DateTime.fromMillisecondsSinceEpoch(data['timestamp'] as int),
          wasBlocked: data['wasBlocked'] as bool,
          votes: 0,
        ).copyWithApiResponse(data);

        final insertedCall = await ScreenedCallsDatabase.instance.insertScreenedCall(screenedCall);

        // Track as new call
        if (insertedCall.id != null) {
          newCallIds.add(insertedCall.id!);
        }

        AppLogger.instance.info('calls', 'Synced stored call: ${screenedCall.phoneNumber} (blocked: ${screenedCall.wasBlocked}, rangeVotes: ${screenedCall.votesWildcard}, rating: ${screenedCall.rating})');
      }

      // Clear the stored results from SharedPreferences after syncing
      await platform.invokeMethod('clearStoredScreeningResults');

      if (storedCalls.isNotEmpty) {
        AppLogger.instance.info('calls', 'Synced ${storedCalls.length} stored screening results');
      }
    }
  } catch (e, s) {
    AppLogger.instance.error('api', 'Error syncing stored screening results', e, s);
  }
}

final router = GoRouter(
  routes: [
    GoRoute(
      path: '/',
      builder: (context, state) {
        return const AppLauncher();
      },
      routes: [
        GoRoute(
          path: 'setup',
          builder: (context, state) => const SetupWizard(),
        ),
        GoRoute(
          path: 'main',
          builder: (context, state) => const MainScreen(),
        ),
        GoRoute(
          path: '$contextPath/mobile/response',
          builder: (context, state) => loginResponsePage(state.uri),
        ),
      ],
    ),
  ],
);

/// The page for the login response that returns the user to the app: verifies
/// the token from the query parameter `loginToken`, or reports the failed
/// login if there is none.
///
/// Logs only whether a token was received, never its value (#872).
@visibleForTesting
Widget loginResponsePage(Uri uri) {
  final loginToken = uri.queryParameters["loginToken"];
  final hasToken = loginToken != null && loginToken.isNotEmpty;
  AppLogger.instance.info('auth',
      'Login response received (${uri.path}), token ${hasToken ? 'present' : 'missing'}');
  if (!hasToken) {
    return LoginFailed();
  } else {
    return VerifyLogin(loginToken);
  }
}

// App launcher that checks setup state and routes accordingly
class AppLauncher extends StatefulWidget {
  const AppLauncher({super.key});

  @override
  State<AppLauncher> createState() => _AppLauncherState();
}

class _AppLauncherState extends State<AppLauncher> {
  @override
  void initState() {
    super.initState();
    _checkSetupState();
  }

  Future<void> _checkSetupState() async {
    // Check for shared intent on cold start
    final initialMedia = await ReceiveSharingIntent.instance.getInitialMedia();
    if (initialMedia.isNotEmpty) {
      final sharedFile = initialMedia.first;
      if (sharedFile.type == SharedMediaType.text) {
        await handleSharedPhoneNumber(sharedFile.path);
        ReceiveSharingIntent.instance.reset();
      }
    }

    // Validate auth token (checks existence and validity)
    bool hasValidToken = await validateAuthToken();

    // Check if permission is granted
    bool hasPermission = await checkPermission();

    if (hasValidToken && hasPermission) {
      final syncInfo = await ScreenedCallsDatabase.instance.getBlocklistSyncInfo();
      if ((syncInfo['version'] as int) == 0) {
        // Cache is empty (migration or first run): full sync, including the wildcard rules.
        BlocklistSyncService.instance.sync();
        registerBlocklistSync();
      } else {
        // Catch up if Android has not run the daily WorkManager task for a while (#503); the
        // catch-up includes the wildcard rules. Otherwise bring just the personal wildcard
        // rules up to date, so a rule created on the website or on another device blocks
        // without opening the blacklist screen (#487).
        SyncCatchUp.instance.check('app start').then((started) {
          if (!started) WildcardSyncService.instance.sync();
        });
      }
    }

    // Navigate based on setup state
    if (mounted) {
      if (hasValidToken && hasPermission) {
        context.go('/main');
      } else {
        context.go('/setup');
      }
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      body: Center(
        child: CircularProgressIndicator(),
      ),
    );
  }
}

/// Setup wizard steps for better readability and type safety.
enum SetupStep {
  /// Welcome screen and PhoneBlock account connection via OAuth.
  welcome,

  /// Call screening permission request step.
  permission,

  /// Setup completion confirmation.
  complete;
}

// Setup wizard with multiple steps
class SetupWizard extends StatefulWidget {
  const SetupWizard({super.key});

  @override
  State<SetupWizard> createState() => _SetupWizardState();
}

class _SetupWizardState extends State<SetupWizard> {
  SetupStep _currentStep = SetupStep.welcome;
  bool _hasAuthToken = false;
  bool _hasPermission = false;

  @override
  void initState() {
    super.initState();
    _checkCurrentState();
  }

  @override
  void didChangeDependencies() {
    super.didChangeDependencies();
    // Refresh state when widget becomes visible (e.g., after returning from OAuth)
    _checkCurrentState();
  }

  Future<void> _checkCurrentState() async {
    bool hasValidToken = await validateAuthToken();
    bool hasPermission = await checkPermission();

    setState(() {
      _hasAuthToken = hasValidToken;
      _hasPermission = hasPermission;

      // Start at the first incomplete step
      if (!_hasAuthToken) {
        _currentStep = SetupStep.welcome;
      } else if (!_hasPermission) {
        _currentStep = SetupStep.permission;
      } else {
        _currentStep = SetupStep.complete;
      }
    });
  }

  Future<void> _connectToPhoneBlock() async {
    final loginUrl = await _getPhoneBlockLoginUrl();
    bool ok = await launchUrl(Uri.parse(loginUrl));
    if (!ok && mounted) {
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text(context.l10n.errorOpeningPhoneBlock)),
      );
    }
    // Note: _hasAuthToken will be updated when user returns via deep link
    // and the SetupWizard rebuilds after VerifyLogin sets the token
  }

  Future<void> _requestPermission() async {
    try {
      bool granted = await platform.invokeMethod("requestPermission");
      setState(() {
        _hasPermission = granted;
      });

      if (granted) {
        setState(() {
          _currentStep = SetupStep.complete;
        });
      } else if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(content: Text(context.l10n.permissionNotGranted)),
        );
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error requesting permission', e, s);
    }
  }

  void _finishSetup() {
    if (_hasAuthToken && _hasPermission) {
      context.go('/main');
    }
  }

  @override
  Widget build(BuildContext context) {
    return PopScope(
      canPop: false,
      onPopInvokedWithResult: (bool didPop, dynamic result) async {
        if (didPop) {
          return;
        }
        // Exit app when back button/gesture is used on setup screen
        SystemNavigator.pop();
      },
      child: Scaffold(
        appBar: AppBar(
          title: Text(context.l10n.setupTitle),
          automaticallyImplyLeading: false,
        ),
        body: Stepper(
        currentStep: _currentStep.index,
        controlsBuilder: (context, details) {
          // Show "Done" button only on the final step when all prerequisites are met
          if (_currentStep == SetupStep.complete && _hasAuthToken && _hasPermission) {
            return Padding(
              padding: const EdgeInsets.only(top: 16),
              child: ElevatedButton(
                onPressed: _finishSetup,
                child: Text(context.l10n.done),
              ),
            );
          }
          // Hide default stepper controls - users navigate by tapping step content buttons
          return const SizedBox.shrink();
        },
        onStepTapped: (step) {
          final tappedStep = SetupStep.values[step];

          setState(() {
            // If tapping the current step and it's completed, collapse it by moving to next incomplete step
            if (tappedStep == _currentStep) {
              if (tappedStep == SetupStep.welcome && _hasAuthToken) {
                _currentStep = SetupStep.permission;
              } else if (tappedStep == SetupStep.permission && _hasPermission) {
                _currentStep = SetupStep.complete;
              }
            } else {
              // Only allow expanding steps that can be started
              bool canExpand = false;

              if (tappedStep == SetupStep.welcome) {
                // Welcome step can always be expanded
                canExpand = true;
              } else if (tappedStep == SetupStep.permission) {
                // Permission step can only be expanded if auth is complete
                canExpand = _hasAuthToken;
              } else if (tappedStep == SetupStep.complete) {
                // Complete step can only be expanded if permission is granted
                canExpand = _hasAuthToken && _hasPermission;
              }

              if (canExpand) {
                _currentStep = tappedStep;
              }
            }
          });
        },
        steps: [
          Step(
            title: Text(context.l10n.welcome),
            subtitle: Text(context.l10n.connectPhoneBlockAccount),
            isActive: true, // Welcome step is always available
            state: _hasAuthToken ? StepState.complete : StepState.indexed,
            content: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  context.l10n.welcomeMessage,
                  style: const TextStyle(fontSize: 14),
                ),
                const SizedBox(height: 16),
                ElevatedButton.icon(
                  onPressed: _connectToPhoneBlock,
                  icon: Icon(_hasAuthToken ? Icons.check_circle : Icons.link),
                  label: Text(_hasAuthToken
                    ? context.l10n.connectedToPhoneBlock
                    : context.l10n.connectToPhoneBlock),
                  style: ElevatedButton.styleFrom(
                    backgroundColor: _hasAuthToken ? Colors.green : null,
                  ),
                ),
                if (_hasAuthToken)
                  Padding(
                    padding: const EdgeInsets.only(top: 8),
                    child: Text(
                      context.l10n.accountConnectedSuccessfully,
                      style: const TextStyle(color: Colors.green, fontWeight: FontWeight.bold),
                    ),
                  ),
              ],
            ),
          ),
          Step(
            title: Text(context.l10n.permissions),
            subtitle: Text(context.l10n.allowCallFiltering),
            isActive: _hasAuthToken, // Active when auth is complete (prerequisite met)
            state: _hasPermission ? StepState.complete : StepState.indexed,
            content: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                Text(
                  context.l10n.permissionsMessage,
                  style: const TextStyle(fontSize: 14),
                ),
                const SizedBox(height: 16),
                ElevatedButton.icon(
                  onPressed: _requestPermission,
                  icon: Icon(_hasPermission ? Icons.check_circle : Icons.security),
                  label: Text(_hasPermission
                    ? context.l10n.permissionGranted
                    : context.l10n.grantPermission),
                  style: ElevatedButton.styleFrom(
                    backgroundColor: _hasPermission ? Colors.green : null,
                  ),
                ),
                if (_hasPermission)
                  Padding(
                    padding: const EdgeInsets.only(top: 8),
                    child: Text(
                      context.l10n.permissionGrantedSuccessfully,
                      style: const TextStyle(color: Colors.green, fontWeight: FontWeight.bold),
                    ),
                  ),
              ],
            ),
          ),
          Step(
            title: Text(context.l10n.done),
            subtitle: Text(context.l10n.setupComplete),
            isActive: _hasAuthToken && _hasPermission, // Active when both prerequisites met
            state: (_hasAuthToken && _hasPermission) ? StepState.complete : StepState.indexed,
            content: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                const Icon(Icons.check_circle_outline, size: 64, color: Colors.green),
                const SizedBox(height: 16),
                Text(
                  context.l10n.setupCompleteMessage,
                  style: const TextStyle(fontSize: 14),
                ),
              ],
            ),
          ),
        ],
      ),
      ),
    );
  }
}

// Main screen (placeholder for now)
/// Main screen displaying the list of screened calls.
class MainScreen extends StatefulWidget {
  const MainScreen({super.key});

  @override
  State<MainScreen> createState() => _MainScreenState();
}

class _MainScreenState extends State<MainScreen> {
  List<ScreenedCall> _screenedCalls = [];
  CallListFilter _callFilter = CallListFilter.all;
  bool _isLoading = true;
  bool _answerbotEnabled = false;
  int _minVotes = 4;
  bool _blockRanges = true;
  int _minRangeVotes = 10;
  FritzBoxConnectionState _fritzboxState = FritzBoxConnectionState.notConfigured;
  CardDavStatus _cardDavStatus = CardDavStatus.notConfigured;
  StreamSubscription<ScreenedCall>? _callScreenedSubscription;
  Offset _lastTapPosition = Offset.zero;

  @override
  void initState() {
    super.initState();
    _loadScreenedCalls();
    _loadBlockingSettings();
    _setupCallScreeningListener();
    _checkPendingSharedNumber();
    _loadAnswerbotEnabled();
    _initFritzBox();
  }

  /// Initializes Fritz!Box service and syncs calls.
  Future<void> _initFritzBox() async {
    // Quick check: if credentials exist, show "offline" immediately instead
    // of "not configured" while the slow connection attempt runs.
    if (await FritzBoxStorage.instance.getCredentials() != null && mounted) {
      setState(() {
        _fritzboxState = FritzBoxConnectionState.offline;
      });
    }
    await FritzBoxService.instance.initialize();
    if (mounted) {
      setState(() {
        _fritzboxState = FritzBoxService.instance.connectionState;
      });
    }
    await _checkFritzBoxConnection();
    // Sync Fritz!Box calls if connected - they'll be loaded with mobile calls
    if (FritzBoxService.instance.isConnected) {
      final newIds = await FritzBoxService.instance.syncCallList();
      // Track synced calls as new
      newCallIds.addAll(newIds);
      // Refresh the call list to include new Fritz!Box calls
      await _loadScreenedCalls();
    }
  }

  /// Syncs Fritz!Box calls (if connected) then reloads the call list.
  Future<void> _refreshCalls() async {
    if (FritzBoxService.instance.isConnected) {
      final newIds = await FritzBoxService.instance.syncCallList();
      newCallIds.addAll(newIds);
    }
    await _loadScreenedCalls();
  }

  /// Checks Fritz!Box connection and CardDAV protection status.
  Future<void> _checkFritzBoxConnection() async {
    await FritzBoxService.instance.checkConnection();
    final connectionState = FritzBoxService.instance.connectionState;

    CardDavStatus cardDavStatus = CardDavStatus.notConfigured;
    if (connectionState == FritzBoxConnectionState.connected) {
      cardDavStatus = await FritzBoxService.instance.syncBlocklistMode();
    }

    if (mounted) {
      setState(() {
        _fritzboxState = connectionState;
        _cardDavStatus = cardDavStatus;
      });
    }
  }

  /// Loads the answerbot enabled setting.
  Future<void> _loadAnswerbotEnabled() async {
    try {
      final enabled = await platform.invokeMethod<bool>("getAnswerbotEnabled");
      setState(() {
        _answerbotEnabled = enabled ?? false;
      });
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error loading answerbot enabled setting', e, s);
    }
  }

  /// Loads blocking settings (minVotes, blockRanges, minRangeVotes) from
  /// SharedPreferences so the call list can determine which numbers would
  /// have been blocked.
  Future<void> _loadBlockingSettings() async {
    try {
      final minVotes = await platform.invokeMethod<int>("getMinVotes");
      final blockRanges = await platform.invokeMethod<bool>("getBlockRanges");
      final minRangeVotes = await platform.invokeMethod<int>("getMinRangeVotes");
      if (mounted) {
        setState(() {
          _minVotes = minVotes ?? 4;
          _blockRanges = blockRanges ?? true;
          _minRangeVotes = minRangeVotes ?? 10;
        });
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error loading blocking settings', e, s);
    }
  }

  /// Checks for pending shared number and opens lookup screen.
  Future<void> _checkPendingSharedNumber() async {
    if (_pendingSharedNumber != null) {
      final number = _pendingSharedNumber!;
      _pendingSharedNumber = null; // Clear it

      AppLogger.instance.info('app', 'Processing pending shared number: $number');

      // Brief delay for screen to finish building
      await Future.delayed(const Duration(milliseconds: 300));

      if (context.mounted) {
        _searchPhoneNumber(number); // Reuses existing lookup method
      }
    }
  }

  @override
  void dispose() {
    _callScreenedSubscription?.cancel();
    super.dispose();
  }

  /// Loads screened calls from the database.
  /// This includes both mobile and Fritz!Box calls from the unified table.
  Future<void> _loadScreenedCalls() async {
    setState(() {
      _isLoading = true;
    });

    try {
      final calls = await ScreenedCallsDatabase.instance.getAllScreenedCalls();
      final config = await FritzBoxStorage.instance.getConfig();
      if (!mounted) return;
      setState(() {
        _screenedCalls = calls;
        _callFilter = config?.callListFilter ?? CallListFilter.all;
        _isLoading = false;
      });
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error loading screened calls', e, s);
      setState(() {
        _isLoading = false;
      });
    }
  }

  /// Sets up listener to update list when new calls are screened.
  void _setupCallScreeningListener() {
    _callScreenedSubscription = callScreenedStreamController.stream.listen((screenedCall) {
      // Add the new call to the beginning of the list (most recent first)
      setState(() {
        _screenedCalls.insert(0, screenedCall);
      });

      AppLogger.instance.info('calls', 'MainScreen received new screened call: ${screenedCall.phoneNumber}');
    });
  }

  @override
  Widget build(BuildContext context) {
    return PopScope(
      canPop: false,
      onPopInvokedWithResult: (bool didPop, dynamic result) async {
        if (didPop) {
          return;
        }
        // Exit app when back button/gesture is used on main screen
        SystemNavigator.pop();
      },
      child: Scaffold(
        appBar: AppBar(
          title: Text(context.l10n.appTitle),
          leading: Builder(
            builder: (context) => IconButton(
              icon: const Icon(Icons.menu),
              onPressed: () {
                Scaffold.of(context).openDrawer();
              },
            ),
          ),
          actions: [
            IconButton(
              icon: const Icon(Icons.search),
              tooltip: context.l10n.searchNumber,
              onPressed: () {
                _showSearchDialog(context);
              },
            ),
          ],
        ),
        drawer: _buildDrawer(context),
        body: _isLoading
            ? const Center(child: CircularProgressIndicator())
            : Column(
                children: [
                  // Fritz!Box offline banner
                  if (_fritzboxState == FritzBoxConnectionState.offline ||
                      _fritzboxState == FritzBoxConnectionState.noLocalNetworkAccess)
                    _buildFritzBoxOfflineBanner(context),
                  if (_callFilter.isActive) _buildFilterIndicator(context),
                  // Calls list
                  Expanded(
                    child: _screenedCalls.isEmpty
                        ? _buildEmptyState()
                        : _buildCallsList(),
                  ),
                ],
              ),
        floatingActionButton: _screenedCalls.isNotEmpty
            ? FloatingActionButton(
                onPressed: _deleteAllCalls,
                tooltip: context.l10n.deleteAll,
                child: const Icon(Icons.delete_sweep),
              )
            : null,
      ),
    );
  }

  /// Builds the Fritz!Box offline banner, naming a missing access to the
  /// local network (issue #660) as the reason if so.
  Widget _buildFritzBoxOfflineBanner(BuildContext context) {
    final l10n = AppLocalizations.of(context)!;
    return Container(
      width: double.infinity,
      padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 8),
      color: Colors.orange.withValues(alpha: 0.1),
      child: Row(
        children: [
          const Icon(Icons.cloud_off, size: 18, color: Colors.orange),
          const SizedBox(width: 8),
          Expanded(
            child: Text(
              _fritzboxState == FritzBoxConnectionState.noLocalNetworkAccess
                  ? l10n.localNetworkDenied
                  : l10n.fritzboxOfflineBanner,
              style: const TextStyle(fontSize: 12, color: Colors.orange),
            ),
          ),
        ],
      ),
    );
  }

  /// Shows that the call list filter hides calls, with a link to change it
  /// (issue #294).
  Widget _buildFilterIndicator(BuildContext context) {
    final color = Theme.of(context).colorScheme.primary;
    return InkWell(
      onTap: _openCallFilter,
      child: Padding(
        padding: const EdgeInsets.symmetric(horizontal: 16, vertical: 6),
        child: Row(
          children: [
            Icon(Icons.filter_list, size: 18, color: color),
            const SizedBox(width: 8),
            Expanded(
              child: Text(
                '${context.l10n.callListFiltered} · ${context.l10n.callListChangeFilter}',
                style: TextStyle(fontSize: 12, color: color),
              ),
            ),
          ],
        ),
      ),
    );
  }

  /// Opens the call list filter and applies the changes.
  Future<void> _openCallFilter() async {
    await Navigator.push(
      context,
      MaterialPageRoute(builder: (context) => const CallListFilterScreen()),
    );
    if (mounted) await _loadScreenedCalls();
  }

  /// Builds the calls list with source indicators.
  Widget _buildCallsList() {
    final calls = _callFilter.apply(_screenedCalls);
    if (calls.isEmpty) {
      return RefreshIndicator(
        onRefresh: _refreshCalls,
        child: ListView(
          children: [
            Padding(
              padding: const EdgeInsets.all(32),
              child: Text(
                context.l10n.callListNoMatchingCalls,
                textAlign: TextAlign.center,
                style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                      color: Colors.grey[600],
                    ),
              ),
            ),
          ],
        ),
      );
    }
    return RefreshIndicator(
      onRefresh: _refreshCalls,
      child: ListView.builder(
        padding: EdgeInsets.only(
          bottom: 56 + 2 * kFloatingActionButtonMargin + MediaQuery.paddingOf(context).bottom,
        ),
        itemCount: calls.length,
        itemBuilder: (context, index) {
          final call = calls[index];
          return _buildCallListItem(call);
        },
      ),
    );
  }

  /// Builds the empty state when no calls have been screened yet.
  Widget _buildEmptyState() {
    return RefreshIndicator(
      onRefresh: _refreshCalls,
      child: ListView(
        children: [
          SizedBox(
            height: MediaQuery.of(context).size.height * 0.7,
            child: Center(
              child: Padding(
                padding: const EdgeInsets.all(32.0),
                child: Column(
                  mainAxisAlignment: MainAxisAlignment.center,
                  children: [
                    Icon(
                      Icons.phone_disabled,
                      size: 80,
                      color: Colors.grey[400],
                    ),
                    const SizedBox(height: 24),
                    Text(
                      context.l10n.noCallsYet,
                      style: Theme.of(context).textTheme.headlineSmall?.copyWith(
                            color: Colors.grey[600],
                          ),
                      textAlign: TextAlign.center,
                    ),
                    const SizedBox(height: 12),
                    Text(
                      context.l10n.noCallsDescription,
                      style: Theme.of(context).textTheme.bodyMedium?.copyWith(
                            color: Colors.grey[600],
                          ),
                      textAlign: TextAlign.center,
                    ),
                  ],
                ),
              ),
            ),
          ),
        ],
      ),
    );
  }

  /// Builds a single call list item.
  Widget _buildCallListItem(ScreenedCall call) {
    final wasBlocked = call.wasBlocked;
    // A call blocked by the country filter offers "legitimate" like a server-blocked one: that
    // whitelists the number, which lets it through the country filter next time (#709).
    final serverBlocked = wasBlocked && !call.isWildcardBlocked;
    final source = call.source;
    // A call without a number (#806) can only be deleted: there is nothing to report, copy or
    // look up.
    final hasNumber = call.hasNumber;
    // A contact (#831) is known: neither "report as SPAM" nor "legitimate" applies.
    final isContact = isContactCall(call);

    // Check if call is new (not yet seen by user)
    final bool isNew = call.id != null && newCallIds.contains(call.id);

    // Determine the actual rating to display
    // Use API rating if available, otherwise use generic labels
    final bool hasApiRating = call.rating != null && call.rating != Rating.uNKNOWN;
    final bool hasSpamIndicators = call.votes > 0 || call.votesWildcard > 0;
    // A number should have been blocked if it meets the user's blocking criteria.
    final bool shouldBeBlocked = callShouldBeBlocked(call,
        minVotes: _minVotes, blockRanges: _blockRanges, minRangeVotes: _minRangeVotes);
    // Inline buttons of an unknown call (#831).
    final inlineActions = unknownCallActions(call,
        minVotes: _minVotes,
        blockRanges: _blockRanges,
        minRangeVotes: _minRangeVotes,
        fritzboxState: _fritzboxState);
    // Show "SPAM ?" only for numbers with some spam indicators that don't
    // meet the user's blocking threshold.
    final bool isPotentialSpam = !shouldBeBlocked && hasSpamIndicators;

    final Rating displayRating;
    if (hasApiRating) {
      // Use actual rating from API
      displayRating = call.rating!;
    } else if (wasBlocked || hasSpamIndicators) {
      // Blocked or has spam indicators but no specific rating - generic SPAM
      displayRating = Rating.uNKNOWN;
    } else {
      // Not blocked and no spam indicators - legitimate
      displayRating = Rating.aLEGITIMATE;
    }

    final isLocalRule = call.isWildcardBlocked || call.isCountryBlocked || call.isHiddenNumber;
    final color = isLocalRule ? Colors.orange : bgColor(displayRating);
    final String ratingText = labelText(context, displayRating);

    // Build the display text
    final String displayText;
    final localRule = localRuleBadgeText(context.l10n, call);
    if (localRule != null) {
      displayText = localRule;
    } else if (shouldBeBlocked) {
      // Show the rating for calls that meet the user's blocking criteria
      displayText = ratingText;
    } else if (isPotentialSpam) {
      // Show "{rating} ?" for potential spam (e.g., "SPAM ?")
      displayText = '$ratingText ?';
    } else {
      // Show "Legitim" for non-blocked calls without spam indicators
      displayText = context.l10n.ratingLegitimate;
    }

    return Dismissible(
      key: Key('call_${call.id}'),
      // A call without a number has nothing to report, a contact is known: both can only be
      // swiped away (deleted), not reported.
      direction: hasNumber && !isContact ? DismissDirection.horizontal : DismissDirection.startToEnd,
      background: Container(
        alignment: Alignment.centerLeft,
        padding: const EdgeInsets.only(left: 20),
        color: Colors.red,
        child: Row(
          mainAxisAlignment: MainAxisAlignment.start,
          children: [
            Icon(
              Icons.delete,
              color: Colors.white,
              size: 32,
            ),
            const SizedBox(width: 12),
            Text(
              context.l10n.delete,
              style: const TextStyle(
                color: Colors.white,
                fontSize: 16,
                fontWeight: FontWeight.bold,
              ),
            ),
          ],
        ),
      ),
      secondaryBackground: Container(
        alignment: Alignment.centerRight,
        padding: const EdgeInsets.only(right: 20),
        color: serverBlocked ? Colors.green : Colors.orange,
        child: Row(
          mainAxisAlignment: MainAxisAlignment.end,
          children: [
            Text(
              serverBlocked ? context.l10n.reportAsLegitimate : context.l10n.reportAsSpam,
              style: const TextStyle(
                color: Colors.white,
                fontSize: 16,
                fontWeight: FontWeight.bold,
              ),
            ),
            SizedBox(width: 12),
            Icon(
              serverBlocked ? Icons.check_circle : Icons.report,
              color: Colors.white,
              size: 32,
            ),
          ],
        ),
      ),
      confirmDismiss: (direction) async {
        if (direction == DismissDirection.endToStart) {
          // Swipe left to report
          if (serverBlocked) {
            // Server-blocked SPAM number - report as legitimate
            await _reportAsLegitimate(context, call);
          } else {
            // Not blocked by server (including wildcard) - report as SPAM
            await _reportAsSpam(context, call);
          }
          return false; // Don't dismiss, just report
        } else {
          // Swipe right to delete
          return true; // Allow dismissal
        }
      },
      onDismissed: (direction) {
        _deleteCall(call);
      },
      child: Card(
        margin: const EdgeInsets.symmetric(horizontal: 8, vertical: 4),
        child: InkWell(
          onLongPress: () {},
          onTapDown: (TapDownDetails details) {
            _lastTapPosition = details.globalPosition;
          },
          child: ListTile(
            leading: Stack(
              clipBehavior: Clip.none,
              children: [
                isLocalRule
                    ? CircleAvatar(
                        backgroundColor: Colors.orange.withValues(alpha: 0.1),
                        child: Icon(
                            call.isHiddenNumber
                                ? Icons.visibility_off
                                : call.isCountryBlocked
                                    ? Icons.public_off
                                    : Icons.filter_alt,
                            color: Colors.orange),
                      )
                    : buildRatingAvatar(displayRating),
                if (isNew)
                  Positioned(
                    right: -2,
                    top: -2,
                    child: Container(
                      width: 12,
                      height: 12,
                      decoration: BoxDecoration(
                        color: Colors.blue,
                        shape: BoxShape.circle,
                        border: Border.all(color: Colors.white, width: 2),
                      ),
                    ),
                  ),
                // Mobile source indicator (shown when Fritz!Box calls are also in timeline)
                if (source == CallSource.mobile && _fritzboxState != FritzBoxConnectionState.notConfigured)
                  Positioned(
                    right: -4,
                    bottom: -4,
                    child: Container(
                      padding: const EdgeInsets.all(2),
                      decoration: BoxDecoration(
                        color: Theme.of(context).cardColor,
                        shape: BoxShape.circle,
                      ),
                      child: Icon(
                        Icons.phone_android,
                        size: 14,
                        color: Colors.grey[600],
                      ),
                    ),
                  ),
                // Fritz!Box source indicator
                if (source == CallSource.fritzbox)
                  Positioned(
                    right: -4,
                    bottom: -4,
                    child: Container(
                      padding: const EdgeInsets.all(2),
                      decoration: BoxDecoration(
                        color: Theme.of(context).cardColor,
                        shape: BoxShape.circle,
                      ),
                      child: Icon(
                        Icons.router,
                        size: 14,
                        color: Colors.grey[600],
                      ),
                    ),
                  ),
              ],
            ),
            title: Row(
              children: [
                Expanded(
                  child: Text(
                    call.isHiddenNumber
                        ? context.l10n.hiddenNumber
                        : (call.label ?? call.phoneNumber),
                    style: const TextStyle(
                      fontWeight: FontWeight.bold,
                      fontSize: 16,
                    ),
                  ),
                ),
                const SizedBox(width: 8),
                Container(
                  padding: const EdgeInsets.symmetric(horizontal: 6, vertical: 2),
                  decoration: BoxDecoration(
                    color: color.withValues(alpha: 0.1),
                    borderRadius: BorderRadius.circular(8),
                    border: Border.all(color: color, width: 1),
                  ),
                  child: Text(
                    displayText,
                    style: TextStyle(
                      color: color,
                      fontWeight: FontWeight.bold,
                      fontSize: 11,
                    ),
                  ),
                ),
              ],
            ),
            subtitle: Column(
              crossAxisAlignment: CrossAxisAlignment.start,
              children: [
                if (call.location != null) ...[
                  const SizedBox(height: 2),
                  Row(
                    children: [
                      Icon(
                        Icons.location_on,
                        size: 14,
                        color: Colors.grey[600],
                      ),
                      const SizedBox(width: 4),
                      Flexible(
                        child: Text(
                          call.location!,
                          style: TextStyle(
                            fontSize: 12,
                            color: Colors.grey[600],
                          ),
                          overflow: TextOverflow.ellipsis,
                        ),
                      ),
                    ],
                  ),
                ],
                const SizedBox(height: 4),
                Row(
                  children: [
                    // Call status icon and label
                    ..._buildCallStatusBadge(context, call, source, wasBlocked),
                    const SizedBox(width: 8),
                    Text(
                      _formatTimestamp(call.timestamp),
                      style: TextStyle(
                        fontSize: 12,
                        color: Colors.grey[600],
                      ),
                    ),
                    // Duration for Fritz!Box calls
                    if (call.duration != null && call.duration! > 0) ...[
                      const SizedBox(width: 8),
                      Text(
                        _formatDuration(call.duration!),
                        style: TextStyle(fontSize: 12, color: Colors.grey[600]),
                      ),
                    ],
                  ],
                ),
                const SizedBox(height: 4),
                Row(
                  children: [
                    Expanded(
                      child: Text(
                        _buildReportsText(call),
                        style: TextStyle(
                          fontSize: 12,
                          color: Colors.grey[600],
                        ),
                      ),
                    ),
                    Builder(
                      builder: (buttonContext) {
                        return InkWell(
                          onTap: () {
                            final RenderBox button = buttonContext.findRenderObject() as RenderBox;
                            _lastTapPosition = button.localToGlobal(Offset.zero);
                            _showCallOptions(context, call);
                          },
                          borderRadius: BorderRadius.circular(12),
                          child: Padding(
                            padding: const EdgeInsets.symmetric(horizontal: 4, vertical: 2),
                            child: Icon(
                              Icons.more_vert,
                              size: 18,
                              color: Colors.grey[600],
                            ),
                          ),
                        );
                      },
                    ),
                  ],
                ),
                if (!inlineActions.isEmpty)
                  UnknownCallButtons(
                    actions: inlineActions,
                    onReportSpam: () {
                      _markCallAsSeen(call);
                      _reportAsSpam(context, call);
                    },
                    onAddContact: () {
                      _markCallAsSeen(call);
                      _addContact(context, call, inlineActions.addContact!);
                    },
                  ),
              ],
            ),
            onTap: () {
              _markCallAsSeen(call);
              if (hasNumber) {
                _viewOnPhoneBlock(call);
              }
            },
            onLongPress: () => _showCallOptions(context, call),
          ),
        ),
      ),
    );
  }

  /// Shows a context menu with options for a call.
  void _showCallOptions(BuildContext context, ScreenedCall call) {
    final RenderBox overlay = Overlay.of(context).context.findRenderObject() as RenderBox;

    final items = <PopupMenuEntry<dynamic>>[];

    // Calls without a number (#806) offer only "delete".
    if (call.hasNumber) {
      _addNumberOptions(context, call, items);
    }

    // Always show delete option
    items.add(
      PopupMenuItem(
        child: Row(
          children: [
            Icon(Icons.delete, color: Colors.red),
            SizedBox(width: 12),
            Text(context.l10n.deleteCall),
          ],
        ),
        onTap: () {
          // Need to delay deletion slightly to allow menu to close
          Future.delayed(Duration.zero, () => _deleteCall(call));
        },
      ),
    );

    showMenu(
      context: context,
      position: RelativeRect.fromRect(
        _lastTapPosition & const Size(40, 40),
        Offset.zero & overlay.size,
      ),
      items: items,
    );
  }

  /// Adds "report as SPAM" and "report as legitimate" for [call].
  void _addReportOptions(BuildContext context, ScreenedCall call, List<PopupMenuEntry<dynamic>> items) {
    items.add(
      PopupMenuItem(
        child: Row(
          children: [
            Icon(Icons.report, color: Colors.orange),
            SizedBox(width: 12),
            Text(context.l10n.reportAsSpam),
          ],
        ),
        onTap: () {
          Future.delayed(Duration.zero, () {
            if (context.mounted) {
              _reportAsSpam(context, call);
            }
          });
        },
      ),
    );
    items.add(
      PopupMenuItem(
        child: Row(
          children: [
            Icon(Icons.check_circle, color: Colors.green),
            SizedBox(width: 12),
            Text(context.l10n.reportAsLegitimate),
          ],
        ),
        onTap: () {
          Future.delayed(Duration.zero, () {
            if (context.mounted) {
              _reportAsLegitimate(context, call);
            }
          });
        },
      ),
    );
  }

  /// The call options that need the call's number: report, view on PhoneBlock, copy.
  void _addNumberOptions(BuildContext context, ScreenedCall call, List<PopupMenuEntry<dynamic>> items) {
    // Both reporting options for all calls with a number, except from a contact: a contact is
    // known, there is nothing to report.
    if (!isContactCall(call)) _addReportOptions(context, call, items);

    // View on PhoneBlock option
    items.add(
      PopupMenuItem(
        child: Row(
          children: [
            Icon(Icons.open_in_browser, color: Colors.blue),
            SizedBox(width: 12),
            Text(context.l10n.viewOnPhoneBlockMenu),
          ],
        ),
        onTap: () {
          Future.delayed(Duration.zero, () => _viewOnPhoneBlock(call));
        },
      ),
    );

    // Copy number to clipboard option
    items.add(
      PopupMenuItem(
        child: Row(
          children: [
            Icon(Icons.copy, color: Colors.blueGrey),
            SizedBox(width: 12),
            Text(context.l10n.copyNumber),
          ],
        ),
        onTap: () {
          Future.delayed(Duration.zero, () {
            if (context.mounted) {
              _copyNumber(context, call);
            }
          });
        },
      ),
    );
  }

  /// Adds the caller of [call] as contact to [target] (#831).
  Future<void> _addContact(BuildContext context, ScreenedCall call, ContactTarget target) async {
    switch (target) {
      case ContactTarget.android:
        await _addAndroidContact(context, call);
      case ContactTarget.fritzbox:
        await _addFritzBoxContact(context, call);
    }
  }

  void _showError(BuildContext context, String message) {
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(content: Text(message), backgroundColor: Colors.red),
    );
  }

  /// Opens Android's "new contact" screen with the number of [call]. The
  /// contacts app writes the contact, so no contacts permission is needed.
  /// Whether the user saves it cannot be known, so nothing is updated.
  Future<void> _addAndroidContact(BuildContext context, ScreenedCall call) async {
    bool opened;
    try {
      opened = await platform.invokeMethod<bool>('addContact', {
            'phoneNumber': call.phoneNumber,
          }) ??
          false;
    } on PlatformException catch (e, s) {
      AppLogger.instance.error('contacts', 'Opening new contact screen failed', e, s);
      opened = false;
    }
    if (!opened && context.mounted) {
      _showError(context, context.l10n.noContactsApp);
    }
  }

  /// Writes the caller of a Fritz!Box [call] into a Fritz!Box phonebook.
  Future<void> _addFritzBoxContact(BuildContext context, ScreenedCall call) async {
    final service = FritzBoxService.instance;
    if (!service.isConnected) {
      await service.checkConnection();
      if (!context.mounted) return;
      setState(() => _fritzboxState = service.connectionState);
      if (!service.isConnected) {
        _showError(
            context,
            service.connectionState == FritzBoxConnectionState.noLocalNetworkAccess
                ? context.l10n.localNetworkDenied
                : context.l10n.fritzboxNotReachableForContact);
        return;
      }
    }

    final config = await FritzBoxStorage.instance.getConfig();
    if (!context.mounted) return;
    final name = await showDialog<String>(
      context: context,
      builder: (_) => AddFritzBoxContactDialog(
        number: contactNumber(call.phoneNumber, call.label),
        writer: service,
        storedBookId: config?.contactPhonebookId,
        storedBookName: config?.contactPhonebookName,
        onBookPicked: (book) => FritzBoxStorage.instance.updateConfig(
          contactPhonebookId: book.id,
          contactPhonebookName: book.name,
        ),
      ),
    );
    if (name == null) return;

    // The row shows the name, and "add contact" disappears.
    await ScreenedCallsDatabase.instance.updateLabelByPhoneNumber(call.phoneNumber, name);
    await _loadScreenedCalls();
    if (!context.mounted) return;
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: Text(context.l10n.contactAdded(name)),
        backgroundColor: Colors.green,
      ),
    );
  }

  /// Reports a call as legitimate.
  Future<void> _reportAsLegitimate(BuildContext context, ScreenedCall call) async {
    if (!call.hasNumber) return;
    // Show comment dialog
    final comment = await _showCommentDialog(
      context,
      title: context.l10n.addCommentLegitimate,
      hint: context.l10n.commentHintLegitimate,
    );

    if (comment == null) {
      return; // User cancelled
    }

    try {
      String? token = await getAuthToken();
      if (token == null) {
        if (context.mounted) {
          ScaffoldMessenger.of(context).showSnackBar(
            SnackBar(
              content: Text(context.l10n.notLoggedIn),
              backgroundColor: Colors.red,
            ),
          );
        }
        return;
      }

      // Create RateRequest with LEGITIMATE rating
      final rateRequest = api.RateRequest(
        phone: call.phoneNumber,
        rating: api.Rating.aLegitimate,
        comment: comment,
      );

      // Serialize to JSON
      final buffer = StringBuffer();
      final jsonWriter = jsonStringWriter(buffer);
      rateRequest.writeContent(jsonWriter);
      final jsonBody = buffer.toString();

      // Call the rate API
      final response = await http.post(
        Uri.parse('$pbBaseUrl/api/rate'),
        headers: {
          'Authorization': 'Bearer $token',
          'Content-Type': 'application/json; charset=UTF-8',
        },
        body: jsonBody,
      );

      if (context.mounted) {
        if (response.statusCode == 200) {
          // Update all calls with this phone number to mark as legitimate
          await ScreenedCallsDatabase.instance.updateCallsByPhoneNumber(
            call.phoneNumber,
            false, // Mark as not blocked/legitimate
            rating: Rating.aLEGITIMATE,
          );

          _markCallAsSeen(call);

          // Reload the calls list to reflect the change
          await _loadScreenedCalls();

          if (context.mounted) {
            ScaffoldMessenger.of(context).showSnackBar(
              SnackBar(
                content: Text(context.l10n.reportedAsLegitimate(call.phoneNumber)),
                backgroundColor: Colors.green,
              ),
            );
          }
        } else {
          ScaffoldMessenger.of(context).showSnackBar(
            SnackBar(
              content: Text(context.l10n.reportError(response.statusCode.toString())),
              backgroundColor: Colors.red,
            ),
          );
        }
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error reporting legitimate', e, s);

      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.reportError(e.toString())),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Shows rating selection dialog and reports the call as spam.
  Future<void> _reportAsSpam(BuildContext context, ScreenedCall call) async {
    if (!call.hasNumber) return;
    final rating = await _showRatingDialog(context);

    if (rating == null) {
      return; // User cancelled
    }

    // Show comment dialog after rating is selected
    if (!context.mounted) return;
    final comment = await _showCommentDialog(
      context,
      title: context.l10n.addCommentSpam,
      hint: context.l10n.commentHintSpam,
    );

    if (comment == null) {
      return; // User cancelled
    }

    try {
      String? token = await getAuthToken();
      if (token == null) {
        if (context.mounted) {
          ScaffoldMessenger.of(context).showSnackBar(
            SnackBar(
              content: Text(context.l10n.notLoggedIn),
              backgroundColor: Colors.red,
            ),
          );
        }
        return;
      }

      // Create RateRequest with proper Rating enum from api.dart
      final rateRequest = api.RateRequest(
        phone: call.phoneNumber,
        rating: _convertRating(rating),
        comment: comment,
      );

      // Serialize to JSON using writeContent() (not toString() which includes type info)
      final buffer = StringBuffer();
      final jsonWriter = jsonStringWriter(buffer);
      rateRequest.writeContent(jsonWriter);
      final jsonBody = buffer.toString();

      // Call the rate API
      final response = await http.post(
        Uri.parse('$pbBaseUrl/api/rate'),
        headers: {
          'Authorization': 'Bearer $token',
          'Content-Type': 'application/json; charset=UTF-8',
        },
        body: jsonBody,
      );

      if (context.mounted) {
        if (response.statusCode == 200) {
          // Update all calls with this phone number to mark as blocked with the rating
          await ScreenedCallsDatabase.instance.updateCallsByPhoneNumber(
            call.phoneNumber,
            true, // Mark as blocked/SPAM
            rating: rating, // Store the rating type
          );

          _markCallAsSeen(call);

          // Reload the calls list to reflect the change
          await _loadScreenedCalls();

          if (context.mounted) {
            ScaffoldMessenger.of(context).showSnackBar(
              SnackBar(
                content: Text(context.l10n.reportedAsSpam(call.phoneNumber)),
                backgroundColor: Colors.green,
              ),
            );
          }
        } else {
          ScaffoldMessenger.of(context).showSnackBar(
            SnackBar(
              content: Text(context.l10n.reportError(response.statusCode.toString())),
              backgroundColor: Colors.red,
            ),
          );
        }
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error reporting spam', e, s);

      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.reportError(e.toString())),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Shows a dialog to select spam rating.
  Future<Rating?> _showRatingDialog(BuildContext context) async {
    return showDialog<Rating>(
      context: context,
      builder: (BuildContext context) {
        return AlertDialog(
          title: Text(context.l10n.selectSpamCategory),
          content: SingleChildScrollView(
            child: Column(
              mainAxisSize: MainAxisSize.min,
              children: Rating.values
                  .where((r) => r != Rating.aLEGITIMATE) // Exclude legitimate
                  .map((rating) {
                    final color = bgColor(rating);
                    return ListTile(
                      leading: Icon(ratingIcon(rating), color: color),
                      title: Text(labelText(context, rating), style: TextStyle(color: color, fontWeight: FontWeight.w500)),
                      tileColor: color.withValues(alpha: 0.1),
                      onTap: () {
                        Navigator.of(context).pop(rating);
                      },
                    );
                  })
                  .toList(),
            ),
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(),
              child: Text(context.l10n.cancel),
            ),
          ],
        );
      },
    );
  }

  /// Shows a dialog to optionally enter a comment/reason for the rating.
  /// Returns the comment text or null if cancelled.
  Future<String?> _showCommentDialog(BuildContext context, {required String title, required String hint}) async {
    final controller = TextEditingController();

    return showDialog<String>(
      context: context,
      builder: (BuildContext context) {
        return AlertDialog(
          title: Text(title),
          content: TextField(
            controller: controller,
            decoration: InputDecoration(
              hintText: hint,
              border: const OutlineInputBorder(),
            ),
            maxLines: 3,
            maxLength: 500,
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(null),
              child: Text(context.l10n.cancel),
            ),
            TextButton(
              onPressed: () => Navigator.of(context).pop(controller.text),
              child: Text(context.l10n.report),
            ),
          ],
        );
      },
    );
  }

  /// Converts state.Rating enum to api.Rating enum.
  api.Rating _convertRating(Rating rating) {
    switch (rating) {
      case Rating.aLEGITIMATE: return api.Rating.aLegitimate;
      case Rating.uNKNOWN: return api.Rating.bMissed;
      case Rating.pING: return api.Rating.cPing;
      case Rating.pOLL: return api.Rating.dPoll;
      case Rating.aDVERTISING: return api.Rating.eAdvertising;
      case Rating.gAMBLE: return api.Rating.fGamble;
      case Rating.fRAUD: return api.Rating.gFraud;
    }
  }

  /// Deletes all calls from the database and updates the UI.
  Future<void> _deleteAllCalls() async {
    // Clear UI immediately
    setState(() {
      _screenedCalls.clear();
    });

    try {
      // Delete all from database
      await ScreenedCallsDatabase.instance.deleteAllScreenedCalls();

      AppLogger.instance.info('calls', 'Deleted all calls');
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error deleting all calls', e, s);

      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.errorDeletingAllCalls),
            backgroundColor: Colors.red,
          ),
        );
      }

      // Reload calls from database if deletion failed
      await _loadScreenedCalls();
    }
  }

  /// Deletes a call from the database and updates the UI.
  Future<void> _deleteCall(ScreenedCall call) async {
    // Remove from UI immediately
    setState(() {
      _screenedCalls.remove(call);
    });

    try {
      // Delete from database
      if (call.id != null) {
        await ScreenedCallsDatabase.instance.deleteScreenedCall(call.id!);
      }

      AppLogger.instance.info('calls', 'Deleted call: ${call.phoneNumber}');
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error deleting call', e, s);

      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.errorDeletingCall),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Shows a dialog to search for a phone number.
  void _showSearchDialog(BuildContext context) {
    final TextEditingController controller = TextEditingController();

    showDialog(
      context: context,
      builder: (BuildContext dialogContext) {
        return AlertDialog(
          title: Text(context.l10n.searchPhoneNumber),
          content: TextField(
            controller: controller,
            keyboardType: TextInputType.phone,
            decoration: InputDecoration(
              labelText: context.l10n.enterPhoneNumber,
              hintText: context.l10n.phoneNumberHint,
              border: OutlineInputBorder(),
            ),
            autofocus: true,
            onSubmitted: (value) {
              Navigator.of(dialogContext).pop();
              _searchPhoneNumber(value.trim());
            },
          ),
          actions: [
            TextButton(
              onPressed: () {
                Navigator.of(dialogContext).pop();
              },
              child: Text(context.l10n.cancel),
            ),
            TextButton(
              onPressed: () {
                Navigator.of(dialogContext).pop();
                _searchPhoneNumber(controller.text.trim());
              },
              child: Text(context.l10n.search),
            ),
          ],
        );
      },
    );
  }

  /// Searches for a phone number and opens it in the PhoneBlock WebView.
  Future<void> _searchPhoneNumber(String phoneNumber) async {
    if (phoneNumber.isEmpty) {
      return;
    }

    final cleanedNumber = phoneNumber.trim();

    if (cleanedNumber.isEmpty) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.invalidPhoneNumber),
            backgroundColor: Colors.red,
          ),
        );
      }
      return;
    }

    String? token = await getAuthToken();
    if (token == null) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.notLoggedInShort),
            backgroundColor: Colors.red,
          ),
        );
      }
      return;
    }

    if (mounted) {
      Navigator.push(
        context,
        MaterialPageRoute(
          builder: (context) => PhoneBlockWebView(
            title: cleanedNumber,
            path: '/nums/$cleanedNumber',
            authToken: token,
          ),
        ),
      );
    }
  }

  /// Builds the navigation drawer with menu items.
  Widget _buildDrawer(BuildContext context) {
    return Drawer(
      child: ListView(
        padding: EdgeInsets.only(bottom: MediaQuery.of(context).padding.bottom),
        children: [
          DrawerHeader(
            decoration: BoxDecoration(
              color: Theme.of(context).colorScheme.primary,
            ),
            child: Column(
              mainAxisAlignment: MainAxisAlignment.center,
              children: [
                Image.asset(
                  'assets/images/spam_icon.png',
                  width: 80,
                  height: 80,
                ),
                const SizedBox(height: 8),
                Text(
                  context.l10n.appTitle,
                  style: TextStyle(
                    color: Theme.of(context).colorScheme.onPrimary,
                    fontSize: 20,
                    fontWeight: FontWeight.bold,
                  ),
                ),
              ],
            ),
          ),
          // Fritz!Box menu item
          ListTile(
            leading: _buildFritzBoxIcon(),
            title: Text(AppLocalizations.of(context)!.fritzboxTitle),
            subtitle: Text(_getFritzBoxStatusText(context)),
            onTap: () async {
              Navigator.pop(context); // Close drawer
              await Navigator.push(
                context,
                MaterialPageRoute(builder: (context) => const FritzBoxSettingsScreen()),
              );
              // Reload Fritz!Box state when returning from settings
              if (mounted) {
                await _checkFritzBoxConnection();
                await _loadScreenedCalls();
              }
            },
          ),
          const Divider(),
          ListTile(
            leading: const Icon(Icons.block),
            title: Text(context.l10n.blacklistTitle),
            subtitle: Text(context.l10n.blacklistDescription),
            onTap: () async {
              Navigator.pop(context); // Close drawer

              String? token = await getAuthToken();
              if (token == null) {
                if (context.mounted) {
                  ScaffoldMessenger.of(context).showSnackBar(
                    SnackBar(
                      content: Text(context.l10n.notLoggedInShort),
                      backgroundColor: Colors.red,
                    ),
                  );
                }
                return;
              }

              if (context.mounted) {
                Navigator.push(
                  context,
                  MaterialPageRoute(
                    builder: (context) => BlacklistScreen(authToken: token),
                  ),
                );
              }
            },
          ),
          ListTile(
            leading: const Icon(Icons.check_circle),
            title: Text(context.l10n.whitelistTitle),
            subtitle: Text(context.l10n.whitelistDescription),
            onTap: () async {
              Navigator.pop(context); // Close drawer

              String? token = await getAuthToken();
              if (token == null) {
                if (context.mounted) {
                  ScaffoldMessenger.of(context).showSnackBar(
                    SnackBar(
                      content: Text(context.l10n.notLoggedInShort),
                      backgroundColor: Colors.red,
                    ),
                  );
                }
                return;
              }

              if (context.mounted) {
                Navigator.push(
                  context,
                  MaterialPageRoute(
                    builder: (context) => WhitelistScreen(authToken: token),
                  ),
                );
              }
            },
          ),
          const Divider(),
          ListTile(
            leading: const Icon(Icons.settings),
            title: Text(context.l10n.settings),
            onTap: () async {
              Navigator.pop(context); // Close drawer
              await Navigator.push(
                context,
                MaterialPageRoute(builder: (context) => const SettingsScreen()),
              );
              // Reload settings when returning from settings screen
              if (context.mounted) {
                await _loadAnswerbotEnabled();
                await _loadBlockingSettings();
              }
            },
          ),
          if (_answerbotEnabled)
            ListTile(
              leading: const Icon(Icons.phone_callback),
              title: Text(context.l10n.answerbotMenuTitle),
              subtitle: Text(context.l10n.answerbotMenuDescription),
              onTap: () {
                Navigator.pop(context); // Close drawer
                Navigator.push(
                  context,
                  MaterialPageRoute(builder: (context) => const AnswerBotList()),
                );
              },
            ),
          const Divider(),
          ListTile(
            leading: const Icon(Icons.favorite, color: Colors.orange),
            title: Text(context.l10n.donate),
            subtitle: Text(context.l10n.aboutDescription),
            onTap: () async {
              final title = context.l10n.donate;
              Navigator.pop(context); // Close drawer

              String? token = await getAuthToken();
              if (token == null) {
                return;
              }

              if (context.mounted) {
                Navigator.push(
                  context,
                  MaterialPageRoute(
                    builder: (context) => PhoneBlockWebView(
                      title: title,
                      path: '/support',
                      authToken: token,
                    ),
                  ),
                );
              }
            },
          ),
          ListTile(
            leading: const Icon(Icons.info_outline),
            title: Text(context.l10n.about),
            onTap: () {
              Navigator.pop(context); // Close drawer
              Navigator.push(
                context,
                MaterialPageRoute(builder: (context) => const AboutScreen()),
              );
            },
          ),
        ],
      ),
    );
  }

  /// Opens the phone number on PhoneBlock website in a WebView.
  /// Copies the call's phone number to the system clipboard.
  Future<void> _copyNumber(BuildContext context, ScreenedCall call) async {
    if (!call.hasNumber) return;
    await Clipboard.setData(ClipboardData(text: call.phoneNumber));
    if (!context.mounted) return;
    ScaffoldMessenger.of(context).showSnackBar(
      SnackBar(
        content: Text(context.l10n.numberCopied),
        duration: const Duration(seconds: 2),
      ),
    );
  }

  Future<void> _viewOnPhoneBlock(ScreenedCall call) async {
    if (!call.hasNumber) return;
    String? token = await getAuthToken();
    if (token == null) {
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.notLoggedInShort),
            backgroundColor: Colors.red,
          ),
        );
      }
      return;
    }

    if (mounted) {
      Navigator.push(
        context,
        MaterialPageRoute(
          builder: (context) => PhoneBlockWebView(
            title: call.phoneNumber,
            path: '/nums/${call.phoneNumber}',
            authToken: token,
          ),
        ),
      );
    }
  }

  /// Marks all calls with the same phone number as seen.
  void _markCallAsSeen(ScreenedCall call) {
    final idsToRemove = _screenedCalls
        .where((c) => c.id != null && newCallIds.contains(c.id)
            && (call.hasNumber ? c.phoneNumber == call.phoneNumber : c.id == call.id))
        .map((c) => c.id!)
        .toList();

    if (idsToRemove.isNotEmpty) {
      setState(() {
        newCallIds.removeAll(idsToRemove);
      });
    }
  }

  /// Builds the Fritz!Box drawer icon, with a shield badge when protected.
  Widget _buildFritzBoxIcon() {
    final status = fritzBoxStatus(_fritzboxState, _cardDavStatus);
    final routerColor = fritzBoxStatusColor(status);

    if (status == FritzBoxStatus.protected) {
      return Stack(
        clipBehavior: Clip.none,
        children: [
          Icon(Icons.router, color: routerColor),
          Positioned(
            right: -6,
            bottom: -6,
            child: Container(
              decoration: BoxDecoration(
                color: Theme.of(context).scaffoldBackgroundColor,
                shape: BoxShape.circle,
              ),
              padding: const EdgeInsets.all(1),
              child: const Icon(
                Icons.shield,
                size: 16,
                color: Colors.green,
              ),
            ),
          ),
        ],
      );
    }

    return Icon(Icons.router, color: routerColor);
  }

  /// Gets the status text for Fritz!Box.
  String _getFritzBoxStatusText(BuildContext context) {
    return fritzBoxStatusText(AppLocalizations.of(context)!,
        fritzBoxStatus(_fritzboxState, _cardDavStatus));
  }

  /// Builds the reports text showing votes and range votes.
  String _buildReportsText(ScreenedCall call) {
    if (call.isHiddenNumber) {
      // Nothing is looked up or reported for a call without a number (#806).
      return '';
    }

    if (call.isPersonallyBlocked) {
      final parts = <String>[context.l10n.onPersonalBlocklist];
      if (call.votes > 0) {
        parts.add(context.l10n.reportsCount(call.votes));
      }
      if (call.votesWildcard > call.votes) {
        parts.add(context.l10n.rangeReportsCount(call.votesWildcard));
      }
      return parts.join(', ');
    }

    if (call.isWildcardBlocked) {
      final prefix = call.matchedWildcard;
      if (prefix != null && prefix.isNotEmpty) {
        return context.l10n.matchedWildcardFilter('$prefix*');
      }
      return context.l10n.wildcardBlocked;
    }

    final parts = <String>[];

    if (call.votes > 0) {
      parts.add(context.l10n.reportsCount(call.votes));
    } else if (call.votes < 0) {
      parts.add(context.l10n.legitimateReportsCount(call.votes.abs()));
    }

    if (call.votesWildcard > call.votes) {
      parts.add(context.l10n.rangeReportsCount(call.votesWildcard));
    }

    if (parts.isEmpty) {
      return context.l10n.noReports;
    }

    return parts.join(', ');
  }

  /// Formats the timestamp for display.
  String _formatTimestamp(DateTime timestamp) {
    final now = DateTime.now();
    final today = DateTime(now.year, now.month, now.day);
    final yesterday = today.subtract(const Duration(days: 1));
    final callDate = DateTime(timestamp.year, timestamp.month, timestamp.day);

    final timeFormat = DateFormat('HH:mm');
    final dateFormat = DateFormat('dd.MM.yyyy');

    if (callDate == today) {
      return context.l10n.todayTime(timeFormat.format(timestamp));
    } else if (callDate == yesterday) {
      return context.l10n.yesterdayTime(timeFormat.format(timestamp));
    } else {
      return '${dateFormat.format(timestamp)}, ${timeFormat.format(timestamp)}';
    }
  }

  /// Formats duration in seconds to a readable string (M:SS).
  String _formatDuration(int seconds) {
    final minutes = seconds ~/ 60;
    final secs = seconds % 60;
    return '$minutes:${secs.toString().padLeft(2, '0')}';
  }

  /// Builds the call status badge (blocked/accepted/missed) based on source and call type.
  List<Widget> _buildCallStatusBadge(
    BuildContext context,
    ScreenedCall call,
    CallSource source,
    bool wasBlocked,
  ) {
    IconData icon;
    String label;
    Color color;

    if (wasBlocked) {
      icon = Icons.block;
      color = Colors.red[400]!;
      label = (source == CallSource.fritzbox && call.device != null)
          ? call.device!
          : context.l10n.blocked;
    } else if (source == CallSource.fritzbox && call.callType == FritzBoxCallType.missed) {
      icon = Icons.phone_missed;
      color = Colors.orange[400]!;
      label = context.l10n.missed;
    } else {
      icon = Icons.check_circle_outline;
      color = Colors.green[400]!;
      label = (source == CallSource.fritzbox && call.device != null)
          ? call.device!
          : context.l10n.notBlocked;
    }

    return [
      Icon(icon, size: 14, color: color),
      const SizedBox(width: 4),
      Flexible(
        child: Text(
          label,
          style: TextStyle(
            fontSize: 12,
            color: color,
            fontWeight: FontWeight.w500,
          ),
          overflow: TextOverflow.ellipsis,
        ),
      ),
    ];
  }
}

class VerifyLogin extends StatefulWidget {
  final String token;

  const VerifyLogin(this.token, {super.key});

  @override
  State<StatefulWidget> createState() => VerifyLoginState();
}

class VerifyLoginState extends State<VerifyLogin> {
  late Future<http.Response> checkResult;

  @override
  void initState() {
    super.initState();

    var token = widget.token;
    setAuthToken(token);

    // Verify token and update account settings with device locale
    checkResult = callPhoneBlockApi(pbApiTest, authToken: token).then((response) async {
      if (response.statusCode == 200) {
        AppLogger.instance.info('app', 'login successful');
        // Token is valid, update account settings with device locale
        final localeSettings = await getDeviceLocaleSettings();
        await updateAccountSettings(token, localeSettings);

        // Trigger initial blocklist sync and register periodic sync
        BlocklistSyncService.instance.sync();
        registerBlocklistSync();
      }
      return response;
    });
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: Text(context.l10n.verifyingLoginTitle),
      ),
      body: Column(
        crossAxisAlignment: CrossAxisAlignment.center,
        children: [
          Center(
            child: FutureBuilder(
              future: checkResult,
              builder: (context, state) {
                if (state.hasData) {
                  // Login successful, redirect to setup wizard
                  WidgetsBinding.instance.addPostFrameCallback((_) {
                    context.go('/setup');
                  });
                  return Column(
                    mainAxisAlignment: MainAxisAlignment.center,
                    children: [
                      const Icon(Icons.check_circle, color: Colors.green, size: 64),
                      const SizedBox(height: 16),
                      Text(context.l10n.loginSuccessMessage, style: const TextStyle(fontSize: 18, fontWeight: FontWeight.bold)),
                      const SizedBox(height: 8),
                      Text(context.l10n.redirectingToSetup),
                    ],
                  );
                } else if (state.hasError) {
                  return Column(
                    mainAxisAlignment: MainAxisAlignment.center,
                    children: [
                      const Icon(Icons.error, color: Colors.red, size: 64),
                      const SizedBox(height: 16),
                      Text(context.l10n.tokenVerificationFailed(state.error.toString())),
                      const SizedBox(height: 16),
                      ElevatedButton(
                        onPressed: () => context.go('/setup'),
                        child: Text(context.l10n.backToSetup),
                      ),
                    ],
                  );
                } else {
                  return Column(
                    mainAxisAlignment: MainAxisAlignment.center,
                    children: [
                      const CircularProgressIndicator(),
                      const SizedBox(height: 16),
                      Text(context.l10n.tokenBeingVerified),
                    ],
                  );
                }
              }),
          ),
        ],
      ),
    );
  }
}

class LoginFailed extends StatelessWidget {
  const LoginFailed({super.key});

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: Text(context.l10n.loginFailed),
      ),
      body: Column(
        crossAxisAlignment: CrossAxisAlignment.center,
        children: [
          Center(
            child: Text(context.l10n.noLoginTokenReceived),
          ),
        ],
      ),
    );
  }
}

/// Stores the auth token in both Flutter SharedPreferences (accessible from
/// background isolates for WorkManager sync) and native SharedPreferences
/// (used by CallChecker for call screening).
Future<void> setAuthToken(String token) async {
  final prefs = await SharedPreferences.getInstance();
  await prefs.setString('auth_token', token);
  platform.invokeMethod("setAuthToken", token);
}

/// Reads the auth token from Flutter SharedPreferences.
///
/// On first call after migration from native-only storage, falls back to
/// reading via MethodChannel (foreground only) and copies the value to
/// Flutter SharedPreferences for future background access.
Future<String?> getAuthToken() async {
  final prefs = await SharedPreferences.getInstance();
  var token = prefs.getString('auth_token');
  if (token == null) {
    // Migration: try reading from native SharedPreferences via MethodChannel.
    // This only works when the Flutter engine has an Activity (foreground).
    try {
      token = await platform.invokeMethod<String>("getAuthToken");
      if (token != null) {
        await prefs.setString('auth_token', token);
      }
    } catch (e) {
      // MethodChannel unavailable in background isolate — token stays null.
    }
  }
  return token;
}

/// Registers the daily blocklist sync task with WorkManager.
///
/// Uses a randomized initial delay (0-24h) to distribute server load
/// across all clients. The offset is persisted so the same device
/// always syncs at roughly the same time of day.
Future<void> registerBlocklistSync() async {
  final db = ScreenedCallsDatabase.instance;
  final syncInfo = await db.getBlocklistSyncInfo();
  var offset = syncInfo['syncOffset'] as int;

  if (offset == 0) {
    offset = BlocklistSyncService.generateRandomOffset();
    await db.setBlocklistSyncOffset(offset);
  }

  await Workmanager().registerPeriodicTask(
    'blocklistSync',
    'blocklistSync',
    frequency: const Duration(hours: 24),
    initialDelay: Duration(milliseconds: offset),
    constraints: Constraints(networkType: NetworkType.connected),
    existingWorkPolicy: ExistingPeriodicWorkPolicy.keep,
  );
}

Future<bool> checkPermission() async {
  try {
    return await platform.invokeMethod("checkPermission");
  } catch (e, s) {
    AppLogger.instance.error('api', 'Error checking permission', e, s);
    return false;
  }
}

/// Validates that the auth token is valid by testing it against the API.
/// Returns true if token exists and is valid, false otherwise.
Future<bool> validateAuthToken() async {
  try {
    String? token = await getAuthToken();
    if (token == null) {
      return false;
    }

    final response = await callPhoneBlockApi(pbApiTest, authToken: token);
    return response.statusCode == 200;
  } catch (e, s) {
    AppLogger.instance.error('api', 'Error validating auth token', e, s);
    return false;
  }
}

void registerPhoneBlock(BuildContext context) async {
  final loginUrl = await _getPhoneBlockLoginUrl();
  bool ok = await launchUrl(Uri.parse(loginUrl));
  if (!ok && context.mounted) {
    final snackBar = SnackBar(content: Text(context.l10n.failedToOpenPhoneBlock));
    ScaffoldMessenger.of(context).showSnackBar(snackBar);
  }
}

String labelText(BuildContext context, Rating rating) {
  switch (rating) {
    case Rating.aLEGITIMATE: return context.l10n.ratingLegitimate;
    case Rating.aDVERTISING: return context.l10n.ratingAdvertising;
    case Rating.uNKNOWN: return context.l10n.ratingSpam;
    case Rating.pING: return context.l10n.ratingPingCall;
    case Rating.gAMBLE: return context.l10n.ratingGamble;
    case Rating.fRAUD: return context.l10n.ratingFraud;
    case Rating.pOLL: return context.l10n.ratingPoll;
  }
}

Color bgColor(Rating rating) {
  switch (rating) {
    case Rating.aLEGITIMATE: return const Color.fromRGBO(72, 199, 142, 1);
    case Rating.uNKNOWN: return const Color.fromRGBO(255, 152, 0, 1); // Orange for unknown spam
    case Rating.pING: return const Color.fromRGBO(31, 94, 220, 1);
    case Rating.pOLL: return const Color.fromRGBO(157, 31, 220, 1);
    case Rating.aDVERTISING: return const Color.fromRGBO(255, 152, 0, 1); // Darker orange for better contrast
    case Rating.gAMBLE: return const Color.fromRGBO(241, 122, 70, 1);
    case Rating.fRAUD: return const Color.fromRGBO(241, 70, 104, 1);
  }
}

IconData ratingIcon(Rating rating) {
  switch (rating) {
    case Rating.aLEGITIMATE: return Icons.check;
    case Rating.uNKNOWN: return Icons.question_mark;
    case Rating.pING: return Icons.block;
    case Rating.pOLL: return Icons.query_stats;
    case Rating.aDVERTISING: return Icons.ondemand_video;
    case Rating.gAMBLE: return Icons.videogame_asset_off;
    case Rating.fRAUD: return Icons.warning;
  }
}

/// Converts api.Rating enum to state.Rating enum.
Rating _convertApiRating(api.Rating rating) {
  switch (rating) {
    case api.Rating.aLegitimate: return Rating.aLEGITIMATE;
    case api.Rating.bMissed: return Rating.uNKNOWN;
    case api.Rating.cPing: return Rating.pING;
    case api.Rating.dPoll: return Rating.pOLL;
    case api.Rating.eAdvertising: return Rating.aDVERTISING;
    case api.Rating.fGamble: return Rating.gAMBLE;
    case api.Rating.gFraud: return Rating.fRAUD;
  }
}

/// Creates a CircleAvatar with rating-specific icon and colors.
/// The call list label of a call blocked by a local rule (wildcard prefix, country filter or
/// withheld number), or `null` if the call was decided by the PhoneBlock data.
String? localRuleBadgeText(AppLocalizations l10n, ScreenedCall call) {
  if (call.isHiddenNumber) {
    return l10n.hiddenNumberBlocked;
  }
  if (call.isCountryBlocked) {
    return l10n.countryFilterBlocked;
  }
  if (call.isWildcardBlocked) {
    final prefix = call.matchedWildcard;
    return (prefix != null && prefix.isNotEmpty)
        ? l10n.matchedWildcardFilter('$prefix*')
        : l10n.wildcardBlocked;
  }
  return null;
}

Widget buildRatingAvatar(Rating rating) {
  final color = bgColor(rating);
  return CircleAvatar(
    backgroundColor: color.withValues(alpha: 0.1),
    child: Icon(ratingIcon(rating), color: color),
  );
}

class RateScreen extends StatelessWidget {
  final Call call;

  const RateScreen(this.call, {super.key});

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: Text(context.l10n.ratePhoneNumber(call.phone)),
      ),
      body: Center(
        child: Column(
          mainAxisAlignment: MainAxisAlignment.center,
          children: Rating.values.map((rating) => ratingButton(context, rating, call)).toList()
        )
      ),
    );
  }

  Widget ratingButton(BuildContext context, Rating rating, Call call) {
    final color = bgColor(rating);
    return Container(
      margin: const EdgeInsets.all(10),
      child: ElevatedButton(
        style: ElevatedButton.styleFrom(
          backgroundColor: color.withValues(alpha: 0.1),
          foregroundColor: color,
          shadowColor: Colors.blueGrey,
          elevation: 3,
          shape: RoundedRectangleBorder(
              borderRadius: BorderRadius.circular(32.0)),
          minimumSize: const Size(200, 60),
          maximumSize: const Size(200, 60),
        ),
        onPressed: () {
          Navigator.pop(context);
        },
        child: Row(mainAxisSize: MainAxisSize.max, children: [
          Padding(padding: const EdgeInsets.only(right: 10), child: Icon(ratingIcon(rating))),
          Text(labelText(context, rating), style: const TextStyle(fontWeight: FontWeight.w500)),
        ]),
      ),
    );
  }

}

/// Common WebView screen for displaying PhoneBlock web pages.
///
/// This widget provides a standardized WebView implementation for displaying
/// PhoneBlock service pages within the mobile app. It handles:
/// - Authentication via Bearer token
/// - Loading indicators
/// - Proper User-Agent headers
/// - JavaScript support
class PhoneBlockWebView extends StatefulWidget {
  /// The title to display in the app bar.
  final String title;

  /// The path to load (relative to pbBaseUrl), e.g., '/settings' or '/nums/+1234567890'.
  final String path;

  /// The authentication token for API access.
  final String authToken;

  const PhoneBlockWebView({
    super.key,
    required this.title,
    required this.path,
    required this.authToken,
  });

  @override
  State<PhoneBlockWebView> createState() => _PhoneBlockWebViewState();
}

class _PhoneBlockWebViewState extends State<PhoneBlockWebView> {
  late final WebViewController _controller;
  bool _isLoading = true;

  @override
  void initState() {
    super.initState();

    _controller = WebViewController()
      ..setJavaScriptMode(JavaScriptMode.unrestricted)
      ..setUserAgent('PhoneBlockMobile/$appVersion')
      ..setNavigationDelegate(
        NavigationDelegate(
          onProgress: (int progress) {
            // Use progress callback for reliable loading state tracking.
            // loadRequest() with custom headers may not trigger onPageStarted/onPageFinished reliably.
            setState(() {
              _isLoading = progress < 100;
            });
          },
          onNavigationRequest: (NavigationRequest request) {
            // Intercept all navigation requests to add custom headers
            if (request.url.startsWith(pbBaseUrl)) {
              // This is a PhoneBlock page - load it with our custom headers
              _loadPageWithHeaders(request.url);
            } else {
              // External link - open in system browser instead of WebView
              _launchExternalUrl(request.url);
            }
            // Prevent default navigation since we're handling it ourselves
            return NavigationDecision.prevent;
          },
        ),
      );

    _loadPageWithHeaders('$pbBaseUrl${widget.path}');
  }

  /// Loads a page with custom headers (Authorization and Accept-Language).
  Future<void> _loadPageWithHeaders(String url) async {
    // Show loading indicator immediately
    setState(() {
      _isLoading = true;
    });

    // Get device locale for Accept-Language header
    final languageTag = getDeviceLocale();

    AppLogger.instance.info('app', "Loading with language '$languageTag': $url");

    await _controller.loadRequest(
      Uri.parse(url),
      headers: {
        'Authorization': 'Bearer ${widget.authToken}',
        'Accept-Language': languageTag,
      },
    );
  }

  /// Opens an external URL in the system's default browser.
  Future<void> _launchExternalUrl(String url) async {
    final uri = Uri.parse(url);
    if (await canLaunchUrl(uri)) {
      await launchUrl(uri, mode: LaunchMode.externalApplication);
    } else {
      AppLogger.instance.error('app', 'Could not launch external URL: $url');
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: Text(widget.title),
      ),
      body: Stack(
        children: [
          WebViewWidget(controller: _controller),
          if (_isLoading)
            Container(
              color: Colors.white.withValues(alpha: 0.8),
              child: const Center(
                child: CircularProgressIndicator(),
              ),
            ),
        ],
      ),
    );
  }
}

/// Settings screen for app configuration.
class SettingsScreen extends StatefulWidget {
  const SettingsScreen({super.key});

  @override
  State<SettingsScreen> createState() => _SettingsScreenState();
}

class _SettingsScreenState extends State<SettingsScreen> {
  int _minVotes = 4;
  bool _blockRanges = true;
  int _minRangeVotes = 10;
  int _retentionDays = retentionDefault;
  bool _notificationsEnabled = true;
  String _themeMode = 'system';
  bool _answerbotEnabled = false;
  bool _isLoading = true;
  int _blockedCallsCount = 0;
  int _suspiciousCallsCount = 0;
  int _blocklistCount = 0;
  int _blocklistVersion = 0;
  int _blocklistLastSync = 0;
  bool _isSyncing = false;

  /// Summary of the country filter (#709): the allowed countries, or `null` if it is off.
  String? _countryFilterSummary;

  /// Whether calls with a withheld number are blocked (#806).
  bool _blockHiddenNumbers = false;

  /// Refreshes the sync date/version when a sync completes in the background (#503).
  StreamSubscription<void>? _syncedSubscription;

  @override
  void initState() {
    super.initState();
    _loadSettings();
    _loadCountryFilterSummary();
    _loadBlockHiddenNumbers();
    _syncedSubscription = BlocklistSyncService.instance.onSynced.listen((_) => _reloadSyncInfo());
  }

  @override
  void dispose() {
    _syncedSubscription?.cancel();
    super.dispose();
  }

  Future<void> _reloadSyncInfo() async {
    final syncInfo = await ScreenedCallsDatabase.instance.getBlocklistSyncInfo();
    final blocklistCount = await ScreenedCallsDatabase.instance.getBlocklistCount();
    if (!mounted) return;
    setState(() {
      _blocklistCount = blocklistCount;
      _blocklistVersion = syncInfo['version'] as int;
      _blocklistLastSync = syncInfo['lastSyncTime'] as int;
    });
  }

  /// Load settings from SharedPreferences.
  Future<void> _loadSettings() async {
    try {
      final minVotesResult = await platform.invokeMethod("getMinVotes");
      final blockRangesResult = await platform.invokeMethod("getBlockRanges");
      final minRangeVotesResult = await platform.invokeMethod("getMinRangeVotes");
      final retentionDaysResult = await platform.invokeMethod("getRetentionDays");
      final notificationsEnabledResult = await platform.invokeMethod("getNotificationsEnabled");
      final themeModeResult = await getThemeMode();
      final answerbotEnabledResult = await platform.invokeMethod("getAnswerbotEnabled");
      final blockedCallsCountResult = await platform.invokeMethod("getBlockedCallsCount");
      final suspiciousCallsCountResult = await platform.invokeMethod("getInspectedSuspiciousCount");
      final syncInfo = await ScreenedCallsDatabase.instance.getBlocklistSyncInfo();
      final blocklistCount = await ScreenedCallsDatabase.instance.getBlocklistCount();

      AppLogger.instance.info('settings', "Loaded settings - minVotes: $minVotesResult, blockRanges: $blockRangesResult, minRangeVotes: $minRangeVotesResult, retentionDays: $retentionDaysResult, themeMode: $themeModeResult, answerbotEnabled: $answerbotEnabledResult");

      setState(() {
        _minVotes = minVotesResult ?? 4;
        _blockRanges = blockRangesResult ?? true;
        _minRangeVotes = minRangeVotesResult ?? 10;
        _retentionDays = retentionDaysResult ?? retentionDefault;
        _notificationsEnabled = notificationsEnabledResult ?? true;
        _themeMode = themeModeResult;
        _answerbotEnabled = answerbotEnabledResult ?? false;
        _blockedCallsCount = blockedCallsCountResult ?? 0;
        _suspiciousCallsCount = suspiciousCallsCountResult ?? 0;
        _blocklistCount = blocklistCount;
        _blocklistVersion = syncInfo['version'] as int;
        _blocklistLastSync = syncInfo['lastSyncTime'] as int;
        _isLoading = false;
      });

      AppLogger.instance.info('settings', "Set state - minVotes: $_minVotes, blockRanges: $_blockRanges, minRangeVotes: $_minRangeVotes, themeMode: $_themeMode, answerbotEnabled: $_answerbotEnabled");
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error loading settings', e, s);
      setState(() {
        _isLoading = false;
      });
    }
  }

  Future<void> _loadCountryFilterSummary() async {
    try {
      final settings = await loadCountryFilter();
      String? summary;
      if (settings.enabled && mounted) {
        final countries = await loadCountries(Localizations.localeOf(context).toLanguageTag());
        summary = countryLabels(settings.countries, countries).join(', ');
      }
      if (!mounted) return;
      setState(() => _countryFilterSummary = summary);
    } catch (e, s) {
      AppLogger.instance.error('settings', 'Error loading country filter', e, s);
    }
  }

  Future<void> _loadBlockHiddenNumbers() async {
    try {
      final value = await loadBlockHiddenNumbers();
      if (!mounted) return;
      setState(() => _blockHiddenNumbers = value);
    } catch (e, s) {
      AppLogger.instance.error('settings', 'Error loading hidden number setting', e, s);
    }
  }

  Future<void> _saveBlockHiddenNumbers(BuildContext context, bool value) async {
    AppLogger.instance.info('settings', "Saving blockHiddenNumbers: $value");
    try {
      await saveBlockHiddenNumbers(value);
      if (!mounted) return;
      setState(() => _blockHiddenNumbers = value);
    } catch (e, s) {
      AppLogger.instance.error('settings', 'Error saving hidden number setting', e, s);
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.errorSaving),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Save minimum votes setting.
  Future<void> _saveMinVotes(int value) async {
    AppLogger.instance.info('settings', "Saving minVotes: $value");
    try {
      await platform.invokeMethod("setMinVotes", value);
      AppLogger.instance.info('settings', "Successfully saved minVotes to SharedPreferences: $value");
      setState(() {
        _minVotes = value;
      });
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.settingSaved),
            duration: const Duration(seconds: 2),
          ),
        );
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error saving min votes', e, s);
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.errorSaving),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Save block ranges setting.
  Future<void> _saveBlockRanges(bool value) async {
    AppLogger.instance.info('settings', "Saving blockRanges: $value");
    try {
      await platform.invokeMethod("setBlockRanges", value);
      AppLogger.instance.info('settings', "Successfully saved blockRanges to SharedPreferences: $value");
      setState(() {
        _blockRanges = value;
      });
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error saving block ranges', e, s);
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.errorSaving),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Save minimum range votes setting.
  Future<void> _saveMinRangeVotes(int value) async {
    AppLogger.instance.info('settings', "Saving minRangeVotes: $value");
    try {
      await platform.invokeMethod("setMinRangeVotes", value);
      AppLogger.instance.info('settings', "Successfully saved minRangeVotes to SharedPreferences: $value");
      setState(() {
        _minRangeVotes = value;
      });
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.settingSaved),
            duration: const Duration(seconds: 2),
          ),
        );
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error saving min range votes', e, s);
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.errorSaving),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Save retention days setting.
  Future<void> _saveRetentionDays(int value) async {
    AppLogger.instance.info('settings', "Saving retentionDays: $value");
    try {
      await platform.invokeMethod("setRetentionDays", value);
      AppLogger.instance.info('settings', "Successfully saved retentionDays to SharedPreferences: $value");
      setState(() {
        _retentionDays = value;
      });

      // Clean up old calls immediately when retention period changes
      // (This handles both mobile and Fritz!Box calls in the unified table)
      await ScreenedCallsDatabase.instance.deleteOldScreenedCalls(value);

      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.settingSaved),
            duration: const Duration(seconds: 2),
          ),
        );
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error saving retention days', e, s);
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.errorSaving),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Save notifications enabled setting.
  Future<void> _saveNotificationsEnabled(bool value) async {
    AppLogger.instance.info('settings', "Saving notificationsEnabled: $value");
    try {
      await platform.invokeMethod("setNotificationsEnabled", value);
      AppLogger.instance.info('settings', "Successfully saved notificationsEnabled to SharedPreferences: $value");
      setState(() {
        _notificationsEnabled = value;
      });
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error saving notifications enabled', e, s);
      if (mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.errorSaving),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Save theme mode setting.
  Future<void> _saveThemeMode(BuildContext context, String value) async {
    AppLogger.instance.info('settings', "Saving themeMode: $value");
    try {
      await setThemeMode(value);
      AppLogger.instance.info('settings', "Successfully saved themeMode to SharedPreferences: $value");
      setState(() {
        _themeMode = value;
      });

      // Update the app's theme mode
      if (context.mounted) {
        final appState = context.findAncestorStateOfType<_PhoneBlockAppState>();
        appState?.updateThemeMode(value);

        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.settingSaved),
            duration: const Duration(seconds: 2),
          ),
        );
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error saving theme mode', e, s);
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.errorSaving),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Save answerbot enabled setting.
  Future<void> _saveAnswerbotEnabled(BuildContext context, bool value) async {
    AppLogger.instance.info('settings', "Saving answerbotEnabled: $value");
    try {
      await platform.invokeMethod("setAnswerbotEnabled", value);
      AppLogger.instance.info('settings', "Successfully saved answerbotEnabled to SharedPreferences: $value");
      setState(() {
        _answerbotEnabled = value;
      });
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.settingSaved),
            duration: const Duration(seconds: 2),
          ),
        );
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error saving answerbot enabled', e, s);
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.errorSaving),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Triggers a manual blocklist sync and updates the UI.
  Future<void> _syncBlocklist(BuildContext context) async {
    setState(() {
      _isSyncing = true;
    });

    final success = await BlocklistSyncService.instance.sync();

    if (!context.mounted) return;

    if (success) {
      final syncInfo = await ScreenedCallsDatabase.instance.getBlocklistSyncInfo();
      final blocklistCount = await ScreenedCallsDatabase.instance.getBlocklistCount();

      if (!context.mounted) return;

      setState(() {
        _blocklistCount = blocklistCount;
        _blocklistVersion = syncInfo['version'] as int;
        _blocklistLastSync = syncInfo['lastSyncTime'] as int;
        _isSyncing = false;
      });
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(content: Text(context.l10n.blocklistSyncSuccess)),
      );
    } else {
      setState(() {
        _isSyncing = false;
      });
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(
          content: Text(context.l10n.blocklistSyncFailed),
          backgroundColor: Colors.red,
        ),
      );
    }
  }

  /// Formats a timestamp as a human-readable relative time string.
  String _formatLastSync(BuildContext context, int timestampMs) {
    if (timestampMs == 0) return context.l10n.blocklistLastSyncNever;
    final now = DateTime.now();
    final syncTime = DateTime.fromMillisecondsSinceEpoch(timestampMs);
    final diff = now.difference(syncTime);

    if (diff.inDays > 0) {
      return context.l10n.blocklistLastSyncAgoDays(diff.inDays);
    } else if (diff.inHours > 0) {
      return context.l10n.blocklistLastSyncAgoHours(diff.inHours);
    } else if (diff.inMinutes > 0) {
      return context.l10n.blocklistLastSyncAgoMinutes(diff.inMinutes);
    } else {
      return context.l10n.blocklistLastSyncAgoSeconds(diff.inSeconds);
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: Text(context.l10n.settingsTitle),
      ),
      body: _isLoading
          ? const Center(child: CircularProgressIndicator())
          : ListView(
              children: [
                Padding(
                  padding: const EdgeInsets.all(16.0),
                  child: Text(
                    context.l10n.callScreening,
                    style: const TextStyle(
                      fontSize: 14,
                      fontWeight: FontWeight.bold,
                      color: Colors.grey,
                    ),
                  ),
                ),
                ListTile(
                  title: Text(context.l10n.minReportsCount),
                  subtitle: Text(
                    context.l10n.callsBlockedAfterReports(_minVotes),
                    style: TextStyle(fontSize: 12, color: Colors.grey[600]),
                  ),
                  trailing: DropdownButton<int>(
                    value: _minVotes,
                    items: const [
                      DropdownMenuItem(value: 2, child: Text('2')),
                      DropdownMenuItem(value: 4, child: Text('4')),
                      DropdownMenuItem(value: 10, child: Text('10')),
                      DropdownMenuItem(value: 20, child: Text('20')),
                      DropdownMenuItem(value: 50, child: Text('50')),
                      DropdownMenuItem(value: 100, child: Text('100')),
                    ],
                    onChanged: (value) {
                      if (value != null) {
                        _saveMinVotes(value);
                      }
                    },
                  ),
                ),
                const Divider(),

                // Range blocking toggle
                SwitchListTile(
                  title: Text(context.l10n.blockNumberRanges),
                  subtitle: Text(context.l10n.blockNumberRangesDescription),
                  value: _blockRanges,
                  onChanged: (value) {
                    _saveBlockRanges(value);
                  },
                ),

                // Range threshold (only shown when toggle is active)
                if (_blockRanges)
                  ListTile(
                    title: Text(context.l10n.minSpamReportsInRange),
                    subtitle: Text(
                      context.l10n.rangesBlockedAfterReports(_minRangeVotes),
                      style: TextStyle(fontSize: 12, color: Colors.grey[600]),
                    ),
                    trailing: DropdownButton<int>(
                      value: _minRangeVotes,
                      items: const [
                        DropdownMenuItem(value: 10, child: Text('10')),
                        DropdownMenuItem(value: 20, child: Text('20')),
                        DropdownMenuItem(value: 50, child: Text('50')),
                        DropdownMenuItem(value: 100, child: Text('100')),
                        DropdownMenuItem(value: 500, child: Text('500')),
                      ],
                      onChanged: (value) {
                        if (value != null) {
                          _saveMinRangeVotes(value);
                        }
                      },
                    ),
                  ),
                const Divider(),
                ListTile(
                  title: Text(context.l10n.countryFilterTitle),
                  subtitle: Text(_countryFilterSummary ?? context.l10n.countryFilterOff),
                  trailing: const Icon(Icons.chevron_right),
                  onTap: () async {
                    await Navigator.push(
                      context,
                      MaterialPageRoute(builder: (context) => const CountryFilterScreen()),
                    );
                    _loadCountryFilterSummary();
                  },
                ),
                SwitchListTile(
                  title: Text(context.l10n.blockHiddenNumbers),
                  subtitle: Text(context.l10n.blockHiddenNumbersDescription),
                  value: _blockHiddenNumbers,
                  onChanged: (value) => _saveBlockHiddenNumbers(context, value),
                ),
                const Divider(),
                ListTile(
                  title: Text(context.l10n.mailboxForwardingTitle),
                  subtitle: Text(context.l10n.mailboxForwardingSubtitle),
                  trailing: const Icon(Icons.chevron_right),
                  onTap: () => Navigator.push(
                    context,
                    MaterialPageRoute(builder: (context) => const MailboxForwardingScreen()),
                  ),
                ),
                const Divider(),
                // Retention period setting
                ListTile(
                  title: Text(context.l10n.callHistoryRetention),
                  subtitle: Text(
                    _retentionDays == retentionInfinite
                        ? context.l10n.retentionInfinite
                        : context.l10n.retentionPeriodDescription(_retentionDays),
                    style: TextStyle(fontSize: 12, color: Colors.grey[600]),
                  ),
                  trailing: DropdownButton<int>(
                    value: _retentionDays,
                    items: [
                      DropdownMenuItem(value: 1, child: Text(context.l10n.retentionDays(1))),
                      DropdownMenuItem(value: 3, child: Text(context.l10n.retentionDays(3))),
                      DropdownMenuItem(value: 7, child: Text(context.l10n.retentionDays(7))),
                      DropdownMenuItem(value: retentionInfinite, child: Text(context.l10n.retentionInfiniteOption)),
                    ],
                    onChanged: (value) {
                      if (value != null) {
                        _saveRetentionDays(value);
                      }
                    },
                  ),
                ),

                // Notifications toggle
                SwitchListTile(
                  title: Text(context.l10n.notificationsTitle),
                  subtitle: Text(context.l10n.notificationsDescription),
                  value: _notificationsEnabled,
                  onChanged: (value) {
                    _saveNotificationsEnabled(value);
                  },
                ),
                const Divider(),
                Padding(
                  padding: const EdgeInsets.all(16.0),
                  child: Text(
                    context.l10n.appearance,
                    style: const TextStyle(
                      fontSize: 14,
                      fontWeight: FontWeight.bold,
                      color: Colors.grey,
                    ),
                  ),
                ),
                ListTile(
                  title: Text(context.l10n.themeMode),
                  subtitle: Text(context.l10n.themeModeDescription),
                  trailing: DropdownButton<String>(
                    value: _themeMode,
                    items: [
                      DropdownMenuItem(
                        value: 'system',
                        child: Text(context.l10n.themeModeSystem),
                      ),
                      DropdownMenuItem(
                        value: 'light',
                        child: Text(context.l10n.themeModeLight),
                      ),
                      DropdownMenuItem(
                        value: 'dark',
                        child: Text(context.l10n.themeModeDark),
                      ),
                    ],
                    onChanged: (value) {
                      if (value != null) {
                        _saveThemeMode(context, value);
                      }
                    },
                  ),
                ),
                const Divider(),
                Padding(
                  padding: const EdgeInsets.all(16.0),
                  child: Text(
                    context.l10n.serverSettings,
                    style: const TextStyle(
                      fontSize: 14,
                      fontWeight: FontWeight.bold,
                      color: Colors.grey,
                    ),
                  ),
                ),
                ListTile(
                  title: Text(context.l10n.serverSettings),
                  subtitle: Text(context.l10n.serverSettingsDescription),
                  onTap: () async {
                    final uri = Uri.parse('$pbBaseUrl/settings');
                    if (await canLaunchUrl(uri)) {
                      await launchUrl(uri, mode: LaunchMode.externalApplication);
                    }
                  },
                ),
                const Divider(),
                Padding(
                  padding: const EdgeInsets.all(16.0),
                  child: Text(
                    context.l10n.experimentalFeatures,
                    style: const TextStyle(
                      fontSize: 14,
                      fontWeight: FontWeight.bold,
                      color: Colors.grey,
                    ),
                  ),
                ),
                SwitchListTile(
                  title: Text(context.l10n.answerbotFeature),
                  subtitle: Text(context.l10n.answerbotFeatureDescription),
                  value: _answerbotEnabled,
                  onChanged: (value) {
                    _saveAnswerbotEnabled(context, value);
                  },
                ),
                const Divider(),
                Padding(
                  padding: const EdgeInsets.all(16.0),
                  child: Text(
                    context.l10n.blocklistCache,
                    style: const TextStyle(
                      fontSize: 14,
                      fontWeight: FontWeight.bold,
                      color: Colors.grey,
                    ),
                  ),
                ),
                ListTile(
                  leading: const Icon(Icons.storage),
                  title: Text(context.l10n.blocklistCachedEntries(_blocklistCount)),
                  subtitle: Text(context.l10n.blocklistLastSync(_formatLastSync(context, _blocklistLastSync))),
                  trailing: _blocklistVersion > 0 ? Text('v$_blocklistVersion') : null,
                ),
                ListTile(
                  leading: _isSyncing
                    ? const SizedBox(width: 24, height: 24, child: CircularProgressIndicator(strokeWidth: 2))
                    : const Icon(Icons.sync),
                  title: Text(_isSyncing ? context.l10n.blocklistSyncing : context.l10n.blocklistSyncNow),
                  onTap: _isSyncing ? null : () => _syncBlocklist(context),
                ),
                const Divider(),
                Padding(
                  padding: const EdgeInsets.all(16.0),
                  child: Text(
                    context.l10n.statistics,
                    style: const TextStyle(
                      fontSize: 14,
                      fontWeight: FontWeight.bold,
                      color: Colors.grey,
                    ),
                  ),
                ),
                ListTile(
                  leading: const Icon(Icons.block, color: Colors.red),
                  title: Text(context.l10n.blockedCallsCount),
                  trailing: Text(
                    '$_blockedCallsCount',
                    style: const TextStyle(
                      fontSize: 16,
                      fontWeight: FontWeight.bold,
                    ),
                  ),
                ),
                ListTile(
                  leading: const Icon(Icons.warning, color: Colors.orange),
                  title: Text(context.l10n.suspiciousCallsCount),
                  trailing: Text(
                    '$_suspiciousCallsCount',
                    style: const TextStyle(
                      fontSize: 16,
                      fontWeight: FontWeight.bold,
                    ),
                  ),
                ),
                const Divider(),
                ListTile(
                  leading: const Icon(Icons.bug_report_outlined),
                  title: Text(AppLocalizations.of(context)!.diagnosticLog),
                  onTap: () {
                    Navigator.push(
                      context,
                      MaterialPageRoute(builder: (c) => const LogViewerScreen()),
                    );
                  },
                ),
              ],
            ),
    );
  }
}

/// About screen showing app information, credits, and links.
class AboutScreen extends StatelessWidget {
  const AboutScreen({super.key});

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(
        title: Text(context.l10n.about),
      ),
      body: ListView(
        padding: const EdgeInsets.all(16.0),
        children: [
          // App logo
          Center(
            child: Image.asset(
              'assets/images/spam_icon.png',
              width: 120,
              height: 120,
            ),
          ),
          const SizedBox(height: 16),
          // App title
          Center(
            child: Text(
              context.l10n.appTitle,
              style: const TextStyle(
                fontSize: 24,
                fontWeight: FontWeight.bold,
              ),
            ),
          ),
          const SizedBox(height: 8),
          // Version
          Center(
            child: Text(
              '${context.l10n.version} $appVersion',
              style: TextStyle(
                fontSize: 14,
                color: Colors.grey[600],
              ),
            ),
          ),
          const SizedBox(height: 32),
          // About description
          Text(
            context.l10n.aboutDescription,
            style: const TextStyle(fontSize: 16),
            textAlign: TextAlign.center,
          ),
          const SizedBox(height: 32),
          // Developer
          ListTile(
            leading: const Icon(Icons.person),
            title: Text(context.l10n.developer),
            subtitle: Text(context.l10n.developerName),
          ),
          // Website
          ListTile(
            leading: const Icon(Icons.language),
            title: Text(context.l10n.website),
            subtitle: Text(context.l10n.websiteUrl),
            onTap: () async {
              final url = await buildPhoneBlockUrlWithToken('/');
              final uri = Uri.parse(url);
              if (await canLaunchUrl(uri)) {
                await launchUrl(uri, mode: LaunchMode.externalApplication);
              }
            },
          ),
          // Source code
          ListTile(
            leading: const Icon(Icons.code),
            title: Text(context.l10n.sourceCode),
            subtitle: Text(context.l10n.sourceCodeLicense),
            onTap: () async {
              final url = Uri.parse('https://github.com/haumacher/phoneblock');
              if (await canLaunchUrl(url)) {
                await launchUrl(url, mode: LaunchMode.externalApplication);
              }
            },
          ),
          // Report problem
          ListTile(
            leading: const Icon(Icons.bug_report),
            title: Text(context.l10n.reportProblem),
            subtitle: Text(context.l10n.reportProblemSubtitle),
            onTap: () async {
              final url = Uri.parse('https://github.com/haumacher/phoneblock/issues');
              if (await canLaunchUrl(url)) {
                await launchUrl(url, mode: LaunchMode.externalApplication);
              }
            },
          ),
          const SizedBox(height: 32),
          // Donate button
          Padding(
            padding: const EdgeInsets.symmetric(horizontal: 16.0),
            child: ElevatedButton.icon(
              onPressed: () async {
                String? token = await getAuthToken();
                if (token == null) {
                  return;
                }

                if (context.mounted) {
                  Navigator.push(
                    context,
                    MaterialPageRoute(
                      builder: (context) => PhoneBlockWebView(
                        title: context.l10n.donate,
                        path: '/support',
                        authToken: token,
                      ),
                    ),
                  );
                }
              },
              icon: const Icon(Icons.favorite),
              label: Text(context.l10n.donate),
              style: ElevatedButton.styleFrom(
                backgroundColor: Colors.orange,
                foregroundColor: Colors.white,
                padding: const EdgeInsets.symmetric(vertical: 12.0),
              ),
            ),
          ),
          SizedBox(height: MediaQuery.of(context).padding.bottom + 16),
        ],
      ),
    );
  }
}

/// Type of personalized number list.
enum PersonalizedListType {
  blacklist,
  whitelist,
}

/// Screen displaying the user's personalized number lists (blacklist or whitelist).
class PersonalizedNumberListScreen extends StatefulWidget {
  final String authToken;
  final PersonalizedListType listType;

  const PersonalizedNumberListScreen({
    super.key,
    required this.authToken,
    required this.listType,
  });

  @override
  State<PersonalizedNumberListScreen> createState() => _PersonalizedNumberListScreenState();
}

class _PersonalizedNumberListScreenState extends State<PersonalizedNumberListScreen> {
  List<api.PersonalizedNumber> _numbers = [];
  List<WildcardBlock> _wildcardBlocks = [];
  bool _isLoading = true;
  String? _errorMessage;

  bool get _isBlacklist => widget.listType == PersonalizedListType.blacklist;

  @override
  void initState() {
    super.initState();
    _loadNumbers();
  }

  /// Load the number list from the API and local wildcard blocks.
  Future<void> _loadNumbers() async {
    setState(() {
      _isLoading = true;
      _errorMessage = null;
    });

    try {
      final numberList = _isBlacklist
          ? await fetchBlacklist(widget.authToken)
          : await fetchWhitelist(widget.authToken);

      if (numberList != null) {
        // The server now carries wildcard prefixes inline (#377); split them out so the
        // exact numbers and the wildcard blocks are shown in their respective sections.
        final exact = <api.PersonalizedNumber>[];
        final serverWildcards = <api.PersonalizedNumber>[];
        for (final n in numberList.numbers) {
          (n.wildcard ? serverWildcards : exact).add(n);
        }

        List<WildcardBlock> wildcards = [];
        if (_isBlacklist) {
          wildcards = await WildcardSyncService.instance.reconcile(serverWildcards, widget.authToken);
        }

        setState(() {
          _numbers = exact;
          _wildcardBlocks = wildcards;
          _isLoading = false;
        });
      } else {
        setState(() {
          _errorMessage = context.l10n.errorLoadingList;
          _isLoading = false;
        });
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error loading ${_isBlacklist ? 'blacklist' : 'whitelist'}', e, s);
      setState(() {
        _errorMessage = context.l10n.errorLoadingList;
        _isLoading = false;
      });
    }
  }

  /// Edit the comment for a number in the list.
  Future<void> _editComment(api.PersonalizedNumber personalizedNumber) async {
    final scaffold = ScaffoldMessenger.of(context);
    final localizations = context.l10n;
    final textController = TextEditingController(text: personalizedNumber.comment ?? '');

    final newComment = await showDialog<String>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(localizations.editComment),
        content: TextField(
          controller: textController,
          decoration: InputDecoration(
            labelText: localizations.commentLabel,
            hintText: localizations.commentHint,
          ),
          maxLines: 3,
          autofocus: true,
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(),
            child: Text(localizations.cancel),
          ),
          TextButton(
            onPressed: () => Navigator.of(context).pop(textController.text),
            child: Text(localizations.save),
          ),
        ],
      ),
    );

    if (newComment != null) {
      final success = _isBlacklist
          ? await updateBlacklistComment(personalizedNumber.phone, newComment, widget.authToken)
          : await updateWhitelistComment(personalizedNumber.phone, newComment, widget.authToken);

      if (success) {
        setState(() {
          personalizedNumber.comment = newComment;
        });
        scaffold.showSnackBar(
          SnackBar(
            content: Text(localizations.commentUpdated),
            duration: const Duration(seconds: 2),
          ),
        );
      } else {
        scaffold.showSnackBar(
          SnackBar(
            content: Text(localizations.errorUpdatingComment),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Edit the comment for a wildcard blocking rule.
  Future<void> _editWildcardComment(WildcardBlock block) async {
    final scaffold = ScaffoldMessenger.of(context);
    final localizations = context.l10n;
    final textController = TextEditingController(text: block.comment ?? '');

    final newComment = await showDialog<String>(
      context: context,
      builder: (context) => AlertDialog(
        title: Text(localizations.editComment),
        content: TextField(
          controller: textController,
          decoration: InputDecoration(
            labelText: localizations.commentLabel,
            hintText: localizations.commentHint,
          ),
          maxLines: 3,
          autofocus: true,
        ),
        actions: [
          TextButton(
            onPressed: () => Navigator.of(context).pop(),
            child: Text(localizations.cancel),
          ),
          TextButton(
            onPressed: () => Navigator.of(context).pop(textController.text),
            child: Text(localizations.save),
          ),
        ],
      ),
    );

    if (newComment != null) {
      await ScreenedCallsDatabase.instance.updateWildcardBlockComment(block.id!, newComment);
      setState(() {
        final index = _wildcardBlocks.indexOf(block);
        if (index >= 0) {
          _wildcardBlocks[index] = WildcardBlock(
            id: block.id,
            prefix: block.prefix,
            comment: newComment,
            created: block.created,
          );
        }
      });
      scaffold.showSnackBar(
        SnackBar(
          content: Text(localizations.commentUpdated),
          duration: const Duration(seconds: 2),
        ),
      );
    }
  }

  /// Shows a dialog to enter a phone number for blocking.
  Future<void> _showAddNumberDialog(BuildContext context) async {
    final phoneController = TextEditingController();
    bool isWildcard = false;
    String? errorText;

    final result = await showDialog<({String phone, bool wildcard})>(
      context: context,
      builder: (context) {
        return StatefulBuilder(
          builder: (context, setDialogState) {
            return AlertDialog(
              title: Text(context.l10n.addNumber),
              content: Column(
                mainAxisSize: MainAxisSize.min,
                children: [
                  TextField(
                    controller: phoneController,
                    keyboardType: TextInputType.phone,
                    decoration: InputDecoration(
                      labelText: context.l10n.phoneNumberLabel,
                      hintText: context.l10n.phoneNumberHint,
                      errorText: errorText,
                      errorMaxLines: 3,
                      border: const OutlineInputBorder(),
                      suffixText: isWildcard ? '*' : null,
                      suffixStyle: const TextStyle(
                        fontSize: 20,
                        fontWeight: FontWeight.bold,
                      ),
                    ),
                    onChanged: (_) {
                      if (errorText != null) {
                        setDialogState(() => errorText = null);
                      }
                    },
                  ),
                  if (_isBlacklist) ...[
                    const SizedBox(height: 12),
                    SwitchListTile(
                      title: Text(context.l10n.wildcardToggle),
                      subtitle: isWildcard ? Text(context.l10n.wildcardHint) : null,
                      value: isWildcard,
                      onChanged: (value) {
                        setDialogState(() => isWildcard = value);
                      },
                      contentPadding: EdgeInsets.zero,
                    ),
                  ],
                ],
              ),
              actions: [
                TextButton(
                  onPressed: () => Navigator.of(context).pop(),
                  child: Text(context.l10n.cancel),
                ),
                TextButton(
                  onPressed: () {
                    final parsed = parseNumberInput(
                      phoneController.text,
                      isBlacklist: _isBlacklist,
                      wildcardSelected: isWildcard,
                    );
                    if (parsed.error != null) {
                      setDialogState(() => errorText = switch (parsed.error!) {
                        NumberInputError.invalidPhoneNumber => context.l10n.invalidPhoneNumber,
                        NumberInputError.wildcardOnWhitelist => context.l10n.wildcardOnlyBlacklist,
                      });
                      return;
                    }
                    Navigator.of(context).pop((phone: parsed.phone, wildcard: parsed.wildcard));
                  },
                  child: Text(context.l10n.next),
                ),
              ],
            );
          },
        );
      },
    );

    if (result == null) return;
    if (!context.mounted) return;

    if (_isBlacklist) {
      if (result.wildcard) {
        await _addWildcardNumber(context, result.phone);
      } else {
        await _addExactNumber(context, result.phone);
      }
    } else {
      await _addWhitelistNumber(context, result.phone);
    }
  }

  /// Validates a wildcard prefix and stores it on the server, then locally (#809).
  Future<void> _addWildcardNumber(BuildContext context, String phoneInput) async {
    final prefix = await _normalizeWildcardPrefix(phoneInput);

    if (prefix == null || prefix.length < 2) {
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.wildcardTooShort),
            backgroundColor: Colors.red,
          ),
        );
      }
      return;
    }

    final exists = await ScreenedCallsDatabase.instance.wildcardPrefixExists(prefix);
    if (exists) {
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.wildcardDuplicate),
            backgroundColor: Colors.red,
          ),
        );
      }
      return;
    }

    if (!context.mounted) return;
    final comment = await _showWildcardCommentDialog(context);
    if (comment == null) return;

    final block = WildcardBlock(
      prefix: prefix,
      comment: comment.isEmpty ? null : comment,
      created: DateTime.now(),
    );

    // Server first (#809): the local table mirrors the server (#377), so a rule stored only
    // locally would be deleted again by the next sync.
    final outcome = await addWildcardServerFirst(
      addOnServer: () => addWildcardToServer(prefix, widget.authToken),
      insertLocally: () => ScreenedCallsDatabase.instance.insertWildcardBlockIfAbsent(block),
    );
    if (outcome == WildcardEditOutcome.success) {
      await _loadNumbers();
    }

    if (context.mounted) {
      final success = outcome == WildcardEditOutcome.success;
      ScaffoldMessenger.of(context).showSnackBar(
        SnackBar(
          content: Text(success ? context.l10n.wildcardAdded : context.l10n.wildcardAddFailed),
          backgroundColor: success ? Colors.green : Colors.red,
        ),
      );
    }
  }

  /// Normalizes user input to an international prefix format.
  ///
  /// Accepts formats like "0043", "+43", "0049123", "030" and returns "+43", "+49123", "+4930".
  /// Uses Android's libphonenumber for national format normalization.
  /// Returns null if the input cannot be normalized.
  Future<String?> _normalizeWildcardPrefix(String input) async {
    var cleaned = input.replaceAll(RegExp(r'[\s\-\(\)\/]'), '');

    // Handle 00XX format → +XX
    if (cleaned.startsWith('00') && cleaned.length >= 4) {
      cleaned = '+${cleaned.substring(2)}';
    }

    if (cleaned.startsWith('+')) {
      final afterPlus = cleaned.substring(1);
      if (afterPlus.isEmpty || !RegExp(r'^[0-9]+$').hasMatch(afterPlus)) {
        return null;
      }
      return cleaned;
    }

    // National format (e.g. "030" for Berlin) — normalize via libphonenumber.
    // Pad with zeros to form a plausible phone number, normalize, then trim back.
    if (!RegExp(r'^[0-9]+$').hasMatch(cleaned) || cleaned.isEmpty) {
      return null;
    }
    final padded = cleaned.padRight(11, '0');
    final normalized = await normalizePhoneNumber(padded, countryCode: '');
    if (normalized != null && normalized.startsWith('+')) {
      // Trim back the padded zeros: the normalized prefix has the same
      // number of meaningful digits as the original input.
      final prefixLen = normalized.length - (padded.length - cleaned.length);
      if (prefixLen > 1) {
        return normalized.substring(0, prefixLen);
      }
    }
    return null;
  }

  /// Shows a comment dialog for wildcard rules.
  Future<String?> _showWildcardCommentDialog(BuildContext context) async {
    final controller = TextEditingController();
    return showDialog<String>(
      context: context,
      builder: (BuildContext context) {
        return AlertDialog(
          title: Text(context.l10n.addCommentWildcard),
          content: TextField(
            controller: controller,
            decoration: InputDecoration(
              hintText: context.l10n.commentHintWildcard,
              border: const OutlineInputBorder(),
            ),
            maxLines: 3,
            maxLength: 500,
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(null),
              child: Text(context.l10n.cancel),
            ),
            TextButton(
              onPressed: () => Navigator.of(context).pop(controller.text),
              child: Text(context.l10n.add),
            ),
          ],
        );
      },
    );
  }

  /// Adds an exact phone number via the server rating API.
  Future<void> _addExactNumber(BuildContext context, String phone) async {
    final rating = await _showBlocklistRatingDialog(context);
    if (rating == null) return;

    if (!context.mounted) return;
    final comment = await _showBlocklistCommentDialog(context);
    if (comment == null) return;

    String? token = await getAuthToken();
    if (token == null) {
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.notLoggedIn),
            backgroundColor: Colors.red,
          ),
        );
      }
      return;
    }

    try {
      final rateRequest = api.RateRequest(
        phone: phone,
        rating: _convertStateRatingToApi(rating),
        comment: comment,
      );

      final buffer = StringBuffer();
      final jsonWriter = jsonStringWriter(buffer);
      rateRequest.writeContent(jsonWriter);
      final jsonBody = buffer.toString();

      final response = await http.post(
        Uri.parse('$pbBaseUrl/api/rate'),
        headers: {
          'Authorization': 'Bearer $token',
          'Content-Type': 'application/json; charset=UTF-8',
        },
        body: jsonBody,
      );

      if (response.statusCode == 200) {
        await _loadNumbers();
        if (context.mounted) {
          ScaffoldMessenger.of(context).showSnackBar(
            SnackBar(
              content: Text(context.l10n.numberAdded),
              backgroundColor: Colors.green,
            ),
          );
        }
      } else {
        if (context.mounted) {
          ScaffoldMessenger.of(context).showSnackBar(
            SnackBar(
              content: Text(response.statusCode == 400
                  ? context.l10n.numberRejectedByServer
                  : context.l10n.reportError(response.statusCode.toString())),
              backgroundColor: Colors.red,
            ),
          );
        }
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error adding number', e, s);
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.reportError(e.toString())),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Adds a phone number to the whitelist via the rate API with A_LEGITIMATE rating.
  Future<void> _addWhitelistNumber(BuildContext context, String phone) async {
    String? token = await getAuthToken();
    if (token == null) {
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.notLoggedIn),
            backgroundColor: Colors.red,
          ),
        );
      }
      return;
    }

    try {
      final rateRequest = api.RateRequest(
        phone: phone,
        rating: api.Rating.aLegitimate,
        comment: '',
      );

      final buffer = StringBuffer();
      final jsonWriter = jsonStringWriter(buffer);
      rateRequest.writeContent(jsonWriter);
      final jsonBody = buffer.toString();

      final response = await http.post(
        Uri.parse('$pbBaseUrl/api/rate'),
        headers: {
          'Authorization': 'Bearer $token',
          'Content-Type': 'application/json; charset=UTF-8',
        },
        body: jsonBody,
      );

      if (response.statusCode == 200) {
        await _loadNumbers();
        if (context.mounted) {
          ScaffoldMessenger.of(context).showSnackBar(
            SnackBar(
              content: Text(context.l10n.numberAdded),
              backgroundColor: Colors.green,
            ),
          );
        }
      } else {
        if (context.mounted) {
          ScaffoldMessenger.of(context).showSnackBar(
            SnackBar(
              content: Text(response.statusCode == 400
                  ? context.l10n.numberRejectedByServer
                  : context.l10n.reportError(response.statusCode.toString())),
              backgroundColor: Colors.red,
            ),
          );
        }
      }
    } catch (e, s) {
      AppLogger.instance.error('api', 'Error adding whitelist number', e, s);
      if (context.mounted) {
        ScaffoldMessenger.of(context).showSnackBar(
          SnackBar(
            content: Text(context.l10n.reportError(e.toString())),
            backgroundColor: Colors.red,
          ),
        );
      }
    }
  }

  /// Shows rating selection dialog.
  Future<Rating?> _showBlocklistRatingDialog(BuildContext context) async {
    return showDialog<Rating>(
      context: context,
      builder: (BuildContext context) {
        return AlertDialog(
          title: Text(context.l10n.selectSpamCategory),
          content: SingleChildScrollView(
            child: Column(
              mainAxisSize: MainAxisSize.min,
              children: Rating.values
                  .where((r) => r != Rating.aLEGITIMATE && r != Rating.uNKNOWN)
                  .map((rating) {
                    final color = bgColor(rating);
                    return ListTile(
                      leading: Icon(ratingIcon(rating), color: color),
                      title: Text(labelText(context, rating),
                          style: TextStyle(color: color, fontWeight: FontWeight.w500)),
                      tileColor: color.withValues(alpha: 0.1),
                      onTap: () => Navigator.of(context).pop(rating),
                    );
                  })
                  .toList(),
            ),
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(),
              child: Text(context.l10n.cancel),
            ),
          ],
        );
      },
    );
  }

  /// Shows comment input dialog.
  Future<String?> _showBlocklistCommentDialog(BuildContext context) async {
    final controller = TextEditingController();
    return showDialog<String>(
      context: context,
      builder: (BuildContext context) {
        return AlertDialog(
          title: Text(context.l10n.addCommentSpam),
          content: TextField(
            controller: controller,
            decoration: InputDecoration(
              hintText: context.l10n.commentHintSpam,
              border: const OutlineInputBorder(),
            ),
            maxLines: 3,
            maxLength: 500,
          ),
          actions: [
            TextButton(
              onPressed: () => Navigator.of(context).pop(null),
              child: Text(context.l10n.cancel),
            ),
            TextButton(
              onPressed: () => Navigator.of(context).pop(controller.text),
              child: Text(context.l10n.report),
            ),
          ],
        );
      },
    );
  }

  /// Converts state.Rating to api.Rating.
  api.Rating _convertStateRatingToApi(Rating rating) {
    switch (rating) {
      case Rating.aLEGITIMATE: return api.Rating.aLegitimate;
      case Rating.uNKNOWN: return api.Rating.bMissed;
      case Rating.pING: return api.Rating.cPing;
      case Rating.pOLL: return api.Rating.dPoll;
      case Rating.aDVERTISING: return api.Rating.eAdvertising;
      case Rating.gAMBLE: return api.Rating.fGamble;
      case Rating.fRAUD: return api.Rating.gFraud;
    }
  }

  /// Builds the subtitle for a personalized number tile, showing comment and/or creation date.
  Widget? _buildNumberSubtitle(BuildContext context, api.PersonalizedNumber pn) {
    final comment = pn.comment;
    final created = pn.created;

    final hasComment = comment != null && comment.isNotEmpty;
    final hasDate = created > 0;

    if (!hasComment && !hasDate) return null;

    final dateFormat = DateFormat.yMMMd(Localizations.localeOf(context).toString());

    return Column(
      crossAxisAlignment: CrossAxisAlignment.start,
      children: [
        if (hasComment)
          Text(
            comment!,
            style: TextStyle(color: Colors.grey[600], fontSize: 14),
          ),
        if (hasDate)
          Text(
            context.l10n.personalizedAddedDate(dateFormat.format(DateTime.fromMillisecondsSinceEpoch(created))),
            style: TextStyle(color: Colors.grey[500], fontSize: 12),
          ),
      ],
    );
  }

  Widget _buildNumberTile(
    BuildContext context,
    api.PersonalizedNumber personalizedNumber,
    String Function(String) confirmRemoveMessage,
  ) {
    final phone = personalizedNumber.phone;
    final displayPhone = personalizedNumber.label ?? phone;
    return Dismissible(
      key: Key(phone),
      direction: DismissDirection.endToStart,
      background: Container(
        color: Colors.red,
        alignment: Alignment.centerRight,
        padding: const EdgeInsets.only(right: 20),
        child: Row(
          mainAxisAlignment: MainAxisAlignment.end,
          children: [
            Text(
              context.l10n.delete,
              style: const TextStyle(
                color: Colors.white,
                fontSize: 16,
                fontWeight: FontWeight.bold,
              ),
            ),
            const SizedBox(width: 12),
            const Icon(Icons.delete, color: Colors.white, size: 32),
          ],
        ),
      ),
      confirmDismiss: (direction) async {
        final confirmed = await showDialog<bool>(
          context: context,
          builder: (context) => AlertDialog(
            title: Text(context.l10n.confirmRemoval),
            content: Text(confirmRemoveMessage(displayPhone)),
            actions: [
              TextButton(
                onPressed: () => Navigator.of(context).pop(false),
                child: Text(context.l10n.cancel),
              ),
              TextButton(
                onPressed: () => Navigator.of(context).pop(true),
                child: Text(context.l10n.remove),
              ),
            ],
          ),
        );

        if (confirmed != true) return false;

        final success = _isBlacklist
            ? await removeFromBlacklist(personalizedNumber.phone, widget.authToken)
            : await removeFromWhitelist(personalizedNumber.phone, widget.authToken);

        if (context.mounted) {
          ScaffoldMessenger.of(context).showSnackBar(
            SnackBar(
              content: Text(
                success
                    ? context.l10n.numberRemovedFromList
                    : context.l10n.errorRemovingNumber,
              ),
              backgroundColor: success ? null : Colors.red,
              duration: const Duration(seconds: 2),
            ),
          );
        }

        return success;
      },
      onDismissed: (direction) {
        setState(() {
          _numbers.remove(personalizedNumber);
        });
      },
      child: ListTile(
        leading: _isBlacklist && personalizedNumber.rating != null
            ? buildRatingAvatar(_convertApiRating(personalizedNumber.rating!))
            : buildRatingAvatar(_isBlacklist ? Rating.uNKNOWN : Rating.aLEGITIMATE),
        title: Text(displayPhone),
        subtitle: _buildNumberSubtitle(context, personalizedNumber),
        trailing: IconButton(
          icon: const Icon(Icons.edit_outlined),
          onPressed: () => _editComment(personalizedNumber),
        ),
      ),
    );
  }

  Widget _buildWildcardTile(BuildContext context, WildcardBlock block) {
    final displayPrefix = '${block.prefix}*';
    return Dismissible(
      key: Key('wildcard_${block.id}'),
      direction: DismissDirection.endToStart,
      background: Container(
        color: Colors.red,
        alignment: Alignment.centerRight,
        padding: const EdgeInsets.only(right: 20),
        child: Row(
          mainAxisAlignment: MainAxisAlignment.end,
          children: [
            Text(
              context.l10n.delete,
              style: const TextStyle(
                color: Colors.white,
                fontSize: 16,
                fontWeight: FontWeight.bold,
              ),
            ),
            const SizedBox(width: 12),
            const Icon(Icons.delete, color: Colors.white, size: 32),
          ],
        ),
      ),
      confirmDismiss: (direction) async {
        final confirmed = await showDialog<bool>(
          context: context,
          builder: (context) => AlertDialog(
            title: Text(context.l10n.confirmRemoval),
            content: Text(context.l10n.confirmRemoveWildcard(block.prefix)),
            actions: [
              TextButton(
                onPressed: () => Navigator.of(context).pop(false),
                child: Text(context.l10n.cancel),
              ),
              TextButton(
                onPressed: () => Navigator.of(context).pop(true),
                child: Text(context.l10n.remove),
              ),
            ],
          ),
        );

        if (confirmed != true) return false;

        // Server first (#809): a rule deleted only locally would come back with the next sync.
        final outcome = await removeWildcardServerFirst(
          removeOnServer: () => removeWildcardFromServer(block.prefix, widget.authToken),
          deleteLocally: () => ScreenedCallsDatabase.instance.deleteWildcardBlock(block.id!),
        );
        final success = outcome == WildcardEditOutcome.success;

        if (context.mounted) {
          ScaffoldMessenger.of(context).showSnackBar(
            SnackBar(
              content: Text(success ? context.l10n.wildcardRemoved : context.l10n.wildcardRemoveFailed),
              backgroundColor: success ? null : Colors.red,
              duration: const Duration(seconds: 2),
            ),
          );
        }

        return success;
      },
      onDismissed: (direction) {
        setState(() {
          _wildcardBlocks.remove(block);
        });
      },
      child: ListTile(
        leading: const Icon(Icons.filter_alt, color: Colors.orange),
        title: Text(displayPrefix),
        subtitle: block.comment != null && block.comment!.isNotEmpty
            ? Text(
                block.comment!,
                style: TextStyle(color: Colors.grey[600], fontSize: 14),
              )
            : null,
        trailing: IconButton(
          icon: const Icon(Icons.edit_outlined),
          onPressed: () => _editWildcardComment(block),
        ),
      ),
    );
  }

  @override
  Widget build(BuildContext context) {
    final title = _isBlacklist ? context.l10n.blacklistTitle : context.l10n.whitelistTitle;
    final emptyMessage = _isBlacklist ? context.l10n.blacklistEmpty : context.l10n.whitelistEmpty;
    final emptyHelpText = _isBlacklist ? context.l10n.blacklistEmptyHelp : context.l10n.whitelistEmptyHelp;
    final confirmRemoveMessage = _isBlacklist
        ? (String phone) => context.l10n.confirmRemoveFromBlacklist(phone)
        : (String phone) => context.l10n.confirmRemoveFromWhitelist(phone);

    return Scaffold(
      appBar: AppBar(
        title: Text(title),
      ),
      floatingActionButton: FloatingActionButton(
        onPressed: () => _showAddNumberDialog(context),
        child: const Icon(Icons.add),
      ),
      body: _isLoading
          ? const Center(child: CircularProgressIndicator())
          : _errorMessage != null
              ? Center(
                  child: Column(
                    mainAxisAlignment: MainAxisAlignment.center,
                    children: [
                      const Icon(Icons.error_outline, size: 48, color: Colors.red),
                      const SizedBox(height: 16),
                      Text(_errorMessage!),
                      const SizedBox(height: 16),
                      ElevatedButton(
                        onPressed: _loadNumbers,
                        child: Text(context.l10n.retry),
                      ),
                    ],
                  ),
                )
              : (_numbers.isEmpty && _wildcardBlocks.isEmpty)
                  ? Center(
                      child: Padding(
                        padding: const EdgeInsets.all(24.0),
                        child: Column(
                          mainAxisAlignment: MainAxisAlignment.center,
                          children: [
                            const Icon(Icons.check_circle_outline, size: 48, color: Colors.green),
                            const SizedBox(height: 16),
                            Text(
                              emptyMessage,
                              style: const TextStyle(fontSize: 16),
                            ),
                            const SizedBox(height: 12),
                            Text(
                              emptyHelpText,
                              textAlign: TextAlign.center,
                              style: TextStyle(
                                fontSize: 14,
                                color: Colors.grey[600],
                              ),
                            ),
                          ],
                        ),
                      ),
                    )
                  : RefreshIndicator(
                      onRefresh: _loadNumbers,
                      child: ListView(
                        padding: EdgeInsets.only(
                          bottom: 56 + 2 * kFloatingActionButtonMargin + MediaQuery.paddingOf(context).bottom,
                        ),
                        children: [
                          if (_isBlacklist && _wildcardBlocks.isNotEmpty) ...[
                            Padding(
                              padding: const EdgeInsets.fromLTRB(16, 16, 16, 8),
                              child: Text(
                                context.l10n.wildcardRulesHeader,
                                style: Theme.of(context).textTheme.titleSmall?.copyWith(
                                  color: Colors.grey[600],
                                  fontWeight: FontWeight.bold,
                                ),
                              ),
                            ),
                            ..._wildcardBlocks.map((block) => _buildWildcardTile(context, block)),
                            const Divider(),
                          ],
                          if (_numbers.isNotEmpty) ...[
                            if (_isBlacklist && _wildcardBlocks.isNotEmpty)
                              Padding(
                                padding: const EdgeInsets.fromLTRB(16, 8, 16, 8),
                                child: Text(
                                  context.l10n.blockedNumbersHeader,
                                  style: Theme.of(context).textTheme.titleSmall?.copyWith(
                                    color: Colors.grey[600],
                                    fontWeight: FontWeight.bold,
                                  ),
                                ),
                              ),
                            ..._numbers.map((pn) => _buildNumberTile(context, pn, confirmRemoveMessage)),
                          ],
                        ],
                      ),
                    ),
    );
  }
}

/// Convenience widget for blacklist screen.
class BlacklistScreen extends StatelessWidget {
  final String authToken;

  const BlacklistScreen({super.key, required this.authToken});

  @override
  Widget build(BuildContext context) {
    return PersonalizedNumberListScreen(
      authToken: authToken,
      listType: PersonalizedListType.blacklist,
    );
  }
}

/// Convenience widget for whitelist screen.
class WhitelistScreen extends StatelessWidget {
  final String authToken;

  const WhitelistScreen({super.key, required this.authToken});

  @override
  Widget build(BuildContext context) {
    return PersonalizedNumberListScreen(
      authToken: authToken,
      listType: PersonalizedListType.whitelist,
    );
  }
}
