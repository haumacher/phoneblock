package de.haumacher.phoneblock_mobile;

import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.role.RoleManager;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;
import android.util.Log;
import androidx.core.app.NotificationCompat;

import androidx.annotation.NonNull;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import io.flutter.embedding.android.FlutterActivity;
import io.flutter.embedding.engine.FlutterEngine;
import io.flutter.plugin.common.MethodCall;
import io.flutter.plugin.common.MethodChannel;

import de.haumacher.phoneblock_mobile.log.LogContext;

public class MainActivity extends FlutterActivity {

    public static final String CALL_CHECKER_CHANNEL = "de.haumacher.phoneblock_mobile/call_checker";
    private static final String NOTIFICATION_CHANNEL_ID = "pending_calls";
    private static final int NOTIFICATION_ID = 1;

    /** Constant for infinite retention period (keep all calls) */
    public static final int RETENTION_INFINITE = -1;

    /** Default retention period in days (3 days for privacy) */
    public static final int RETENTION_DEFAULT = 3;

    private MethodChannel _channel;
    private static MainActivity _instance;

    @Override
    public void configureFlutterEngine(@NonNull FlutterEngine flutterEngine) {
        LogContext.init(getApplicationContext());
        super.configureFlutterEngine(flutterEngine);

        _instance = this;
        _channel = new MethodChannel(flutterEngine.getDartExecutor().getBinaryMessenger(), CALL_CHECKER_CHANNEL);
        _channel.setMethodCallHandler(this::processMessage);

        // Wildcard prefixes used to be mirrored here for CallChecker; it now reads them from the
        // SQLite wildcard_blocks table (#487). Drop the stale copy of older versions.
        getPreferences(this).edit().remove("wildcard_prefixes").apply();

        // Create notification channel for pending calls
        createNotificationChannel();
    }

    private void createNotificationChannel() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            NotificationChannel channel = new NotificationChannel(
                NOTIFICATION_CHANNEL_ID,
                getString(R.string.notification_channel_name),
                NotificationManager.IMPORTANCE_LOW
            );
            channel.setDescription(getString(R.string.notification_channel_description));
            channel.setShowBadge(true);

            NotificationManager notificationManager = getSystemService(NotificationManager.class);
            notificationManager.createNotificationChannel(channel);
        }
    }

    /**
     * Updates the notification showing all pending screened calls as a list.
     * @param context Application context
     * @param callsArray JSON array of all pending calls
     */
    private static void updateCallsNotification(Context context, JSONArray callsArray) throws JSONException {
        NotificationManager notificationManager =
            (NotificationManager) context.getSystemService(Context.NOTIFICATION_SERVICE);

        // Build list of notable calls (blocked or suspicious)
        java.util.List<String> lines = new java.util.ArrayList<>();
        for (int i = 0; i < callsArray.length(); i++) {
            JSONObject call = callsArray.getJSONObject(i);
            boolean callBlocked = call.getBoolean("wasBlocked");
            int callVotes = call.optInt("votes", 0);
            int callVotesWildcard = call.optInt("votesWildcard", 0);

            if (callBlocked || callVotes > 0 || callVotesWildcard > 0) {
                String phoneNumber = call.getString("phoneNumber");

                // Use label from API if available, otherwise format locally
                String displayNumber = call.optString("label", null);
                if (CallChecker.HIDDEN_RATING.equals(call.optString("rating", null))) {
                    // A call without a number (#806).
                    displayNumber = context.getString(R.string.notification_hidden_number);
                } else if (displayNumber == null || displayNumber.isEmpty()) {
                    displayNumber = android.telephony.PhoneNumberUtils.formatNumber(
                        phoneNumber, java.util.Locale.getDefault().getCountry());
                    if (displayNumber == null) {
                        displayNumber = phoneNumber;
                    }
                }

                String prefix = callBlocked
                    ? context.getString(R.string.notification_blocked_prefix)
                    : context.getString(R.string.notification_suspicious_prefix);

                lines.add(prefix + " " + displayNumber);
            }
        }

        if (lines.isEmpty()) {
            // No notable calls - remove notification
            notificationManager.cancel(NOTIFICATION_ID);
            return;
        }

        // Create intent to launch app when notification is tapped
        Intent intent = context.getPackageManager().getLaunchIntentForPackage(context.getPackageName());
        PendingIntent pendingIntent = PendingIntent.getActivity(
            context,
            0,
            intent,
            PendingIntent.FLAG_IMMUTABLE | PendingIntent.FLAG_UPDATE_CURRENT
        );

        // Build inbox style with list of calls
        NotificationCompat.InboxStyle inboxStyle = new NotificationCompat.InboxStyle();
        for (String line : lines) {
            inboxStyle.addLine(line);
        }

        String title = context.getResources().getQuantityString(
            R.plurals.notification_title, lines.size(), lines.size());

        NotificationCompat.Builder builder = new NotificationCompat.Builder(context, NOTIFICATION_CHANNEL_ID)
            .setSmallIcon(android.R.drawable.ic_menu_call)
            .setContentTitle(title)
            .setContentText(lines.get(lines.size() - 1))  // Show last call when collapsed
            .setStyle(inboxStyle)
            .setNumber(lines.size())
            .setPriority(NotificationCompat.PRIORITY_DEFAULT)
            .setAutoCancel(true)
            .setContentIntent(pendingIntent);

        notificationManager.notify(NOTIFICATION_ID, builder.build());
    }

    /**
     * Clears all pending call notifications.
     * @param context Application context
     */
    private static void clearPendingCallsNotifications(Context context) {
        NotificationManager notificationManager =
            (NotificationManager) context.getSystemService(Context.NOTIFICATION_SERVICE);
        notificationManager.cancel(NOTIFICATION_ID);
    }

    @Override
    protected void onDestroy() {
        _instance = null;
        super.onDestroy();
    }

    /** Convenience overload without matchedWildcard parameter. */
    public static void reportScreenedCall(Context context, String phoneNumber, boolean wasBlocked, int votes, int votesWildcard, String rating, String label, String location) {
        reportScreenedCall(context, phoneNumber, wasBlocked, votes, votesWildcard, rating, label, location, null, false);
    }

    /**
     * Reports a screened call result to Flutter.
     * Called by CallChecker when a call is screened.
     *
     * If Flutter is active, sends directly via MethodChannel for immediate storage.
     * If Flutter is NOT active, stores in SharedPreferences for later sync on app launch.
     * This ensures no screening results are lost regardless of app state.
     *
     * @param context The context (usually the CallChecker service)
     * @param phoneNumber The phone number that was screened
     * @param wasBlocked true if the call was blocked as SPAM, false if accepted
     * @param votes Number of votes from PhoneBlock database
     * @param votesWildcard Number of range votes (aggregated from similar numbers)
     * @param rating The rating/category of the call (e.g., "C_PING", "E_ADVERTISING", null for legitimate)
     * @param label Formatted phone number for display (e.g., "(DE) 030 12345678"), may be null
     * @param location City or region where the call originated (e.g., "Berlin"), may be null
     * @param matchedWildcard The wildcard prefix that matched (e.g., "+4930"), null if not wildcard-blocked
     * @param blackListed true if the number is on the user's personal blocklist
     */
    public static void reportScreenedCall(Context context, String phoneNumber, boolean wasBlocked, int votes, int votesWildcard, String rating, String label, String location, String matchedWildcard, boolean blackListed) {
        long timestamp = System.currentTimeMillis();

        // Update call counters
        if (wasBlocked) {
            incrementBlockedCallsCount(context);
        } else if (votes > 0 || votesWildcard > 0) {
            // Suspicious call: has votes but wasn't blocked (below threshold)
            incrementSuspiciousCallsCount(context);
        }

        // Check if Flutter is active
        if (_instance != null && _instance._channel != null) {
            // Flutter is running - send directly via MethodChannel
            java.util.Map<String, Object> data = new java.util.HashMap<>();
            data.put("phoneNumber", phoneNumber);
            data.put("wasBlocked", wasBlocked);
            data.put("votes", votes);
            data.put("votesWildcard", votesWildcard);
            data.put("timestamp", timestamp);
            if (rating != null) {
                data.put("rating", rating);
            }
            if (label != null) {
                data.put("label", label);
            }
            if (location != null) {
                data.put("location", location);
            }
            if (matchedWildcard != null) {
                data.put("matchedWildcard", matchedWildcard);
            }
            if (blackListed) {
                data.put("blackListed", true);
            }

            _instance._channel.invokeMethod("onCallScreened", data);
        } else {
            // Flutter is NOT running - store in SharedPreferences for later sync
            try {
                SharedPreferences prefs = getPreferences(context);

                // Get existing array of stored calls
                String storedCallsJson = prefs.getString("pending_screened_calls", "[]");
                JSONArray callsArray = new JSONArray(storedCallsJson);

                // Create new call JSON object
                JSONObject callJson = new JSONObject();
                callJson.put("phoneNumber", phoneNumber);
                callJson.put("wasBlocked", wasBlocked);
                callJson.put("votes", votes);
                callJson.put("votesWildcard", votesWildcard);
                callJson.put("timestamp", timestamp);
                if (rating != null) {
                    callJson.put("rating", rating);
                }
                if (label != null) {
                    callJson.put("label", label);
                }
                if (location != null) {
                    callJson.put("location", location);
                }
                if (matchedWildcard != null) {
                    callJson.put("matchedWildcard", matchedWildcard);
                }
                if (blackListed) {
                    callJson.put("blackListed", blackListed);
                }

                // Add to array
                callsArray.put(callJson);

                // Save back to SharedPreferences
                prefs.edit().putString("pending_screened_calls", callsArray.toString()).apply();

                // Update notification showing all notable calls (blocked or suspicious)
                if (areNotificationsEnabled(context)) {
                    updateCallsNotification(context, callsArray);
                }
                Log.d(MainActivity.class.getName(), "Stored " + (wasBlocked ? "blocked" : "suspicious") + " call for later sync: " + phoneNumber);
            } catch (JSONException e) {
                Log.e(MainActivity.class.getName(), "Error storing screening result in SharedPreferences", e);
            }
        }
    }

    private void processMessage(MethodCall methodCall, MethodChannel.Result result) {
        switch (methodCall.method) {
            case "requestPermission":
                requestPermission(result);
                break;

            case "checkPermission":
                result.success(checkPermission());
                break;

            case "checkLocalNetworkPermission":
                result.success(checkLocalNetworkPermission());
                break;

            case "requestLocalNetworkPermission":
                requestLocalNetworkPermission(result);
                break;

            case "addContact":
                result.success(openNewContact(methodCall.argument("phoneNumber")));
                break;

            case "openAppSettings":
                openAppSettings();
                result.success(null);
                break;

            case "discoverFritzBoxes": {
                Integer timeoutMs = methodCall.argument("timeoutMs");
                FritzBoxNsdBrowser.search(this, timeoutMs == null ? 3000 : timeoutMs, result::success);
                break;
            }

            case "setAuthToken":
                setAuthToken((String) methodCall.arguments);
                result.success(null);
                break;

            case "getAuthToken":
                result.success(getAuthToken());
                break;

            case "setQueryUrl":
                setQueryUrl((String) methodCall.arguments);
                result.success(null);
                break;

            case "getStoredScreeningResults":
                result.success(getStoredScreeningResults());
                break;

            case "clearStoredScreeningResults":
                clearStoredScreeningResults();
                result.success(null);
                break;

            case "getMinVotes":
                result.success(getMinVotes());
                break;

            case "setMinVotes":
                setMinVotes((Integer) methodCall.arguments);
                result.success(null);
                break;

            case "getBlockRanges":
                result.success(getBlockRanges());
                break;

            case "setBlockRanges":
                setBlockRanges((Boolean) methodCall.arguments);
                result.success(null);
                break;

            case "getMinRangeVotes":
                result.success(getMinRangeVotes());
                break;

            case "setMinRangeVotes":
                setMinRangeVotes((Integer) methodCall.arguments);
                result.success(null);
                break;

            case "getCountryFilter":
                result.success(getCountryFilter());
                break;

            case "setCountryFilter": {
                Boolean enabled = methodCall.argument("enabled");
                java.util.List<String> countries = methodCall.argument("countries");
                CountryFilter.store(getPreferences(this), Boolean.TRUE.equals(enabled),
                    countries != null ? countries : java.util.Collections.emptyList());
                Log.d(MainActivity.class.getName(), "setCountryFilter: " + enabled + " " + countries);
                result.success(null);
                break;
            }

            case "getBlockHiddenNumbers":
                result.success(getPreferences(this).getBoolean(CallChecker.KEY_BLOCK_HIDDEN, false));
                break;

            case "setBlockHiddenNumbers":
                getPreferences(this).edit()
                    .putBoolean(CallChecker.KEY_BLOCK_HIDDEN, Boolean.TRUE.equals(methodCall.arguments))
                    .apply();
                Log.d(MainActivity.class.getName(), "setBlockHiddenNumbers: " + methodCall.arguments);
                result.success(null);
                break;

            case "getCountries":
                result.success(CountryFilter.countries((String) methodCall.arguments));
                break;

            case "getRetentionDays":
                result.success(getRetentionDays());
                break;

            case "setRetentionDays":
                setRetentionDays((Integer) methodCall.arguments);
                result.success(null);
                break;

            case "setAppVersion":
                setAppVersion((String) methodCall.arguments);
                result.success(null);
                break;

            case "getThemeMode":
                result.success(getThemeMode());
                break;

            case "setThemeMode":
                setThemeMode((String) methodCall.arguments);
                result.success(null);
                break;

            case "getNotificationsEnabled":
                result.success(getNotificationsEnabled());
                break;

            case "setNotificationsEnabled":
                setNotificationsEnabled((Boolean) methodCall.arguments);
                result.success(null);
                break;

            case "getAnswerbotEnabled":
                result.success(getAnswerbotEnabled());
                break;

            case "setAnswerbotEnabled":
                setAnswerbotEnabled((Boolean) methodCall.arguments);
                result.success(null);
                break;

            case "getBlockedCallsCount":
                result.success(getBlockedCallsCount());
                break;

            case "incrementBlockedCallsCount":
                incrementBlockedCallsCount(this);
                result.success(null);
                break;

            case "getInspectedSuspiciousCount":
                result.success(getInspectedSuspiciousCount());
                break;

            case "incrementInspectedSuspiciousCount":
                incrementSuspiciousCallsCount(this);
                result.success(null);
                break;

            case "normalizePhoneNumber":
                String rawNumber = methodCall.argument("phoneNumber");
                String countryCode = methodCall.argument("countryCode");
                if (countryCode == null || countryCode.isEmpty()) {
                    countryCode = java.util.Locale.getDefault().getCountry();
                }
                String normalized = PhoneNumberUtils.normalizeToInternationalFormat(rawNumber, countryCode);
                result.success(normalized);
                break;
        }
    }

    /**
     * Retrieves all stored screening results from SharedPreferences.
     * These are calls that were screened while the Flutter app was not running.
     *
     * @return List of maps containing screening result data
     */
    private java.util.List<java.util.Map<String, Object>> getStoredScreeningResults() {
        java.util.List<java.util.Map<String, Object>> results = new java.util.ArrayList<>();

        try {
            SharedPreferences prefs = getPreferences(this);
            String storedCallsJson = prefs.getString("pending_screened_calls", "[]");
            JSONArray callsArray = new JSONArray(storedCallsJson);

            for (int i = 0; i < callsArray.length(); i++) {
                JSONObject callJson = callsArray.getJSONObject(i);

                java.util.Map<String, Object> data = new java.util.HashMap<>();
                data.put("phoneNumber", callJson.getString("phoneNumber"));
                data.put("wasBlocked", callJson.getBoolean("wasBlocked"));
                data.put("votes", callJson.getInt("votes"));
                data.put("votesWildcard", callJson.optInt("votesWildcard", 0));
                data.put("timestamp", callJson.getLong("timestamp"));
                if (callJson.has("rating")) {
                    data.put("rating", callJson.getString("rating"));
                }
                if (callJson.has("label")) {
                    data.put("label", callJson.getString("label"));
                }
                if (callJson.has("location")) {
                    data.put("location", callJson.getString("location"));
                }
                if (callJson.has("matchedWildcard")) {
                    data.put("matchedWildcard", callJson.getString("matchedWildcard"));
                }
                if (callJson.optBoolean("blackListed", false)) {
                    data.put("blackListed", true);
                }
                results.add(data);
            }
        } catch (JSONException e) {
            Log.e(MainActivity.class.getName(), "Error reading stored screening results", e);
        }

        return results;
    }

    /**
     * Clears all stored screening results from SharedPreferences.
     * Called after syncing to the Flutter database.
     */
    private void clearStoredScreeningResults() {
        SharedPreferences prefs = getPreferences(this);
        prefs.edit().remove("pending_screened_calls").apply();

        // Clear all notifications since all pending calls have been synced
        clearPendingCallsNotifications(this);
        Log.d(MainActivity.class.getName(), "Cleared pending calls notifications after syncing");
    }

    private String getAuthToken() {
        SharedPreferences prefs = getPreferences(this);
        return prefs.getString("auth_token", null);
    }

    private void setAuthToken(String authToken) {
        SharedPreferences prefs = getPreferences(this);
        prefs.edit().putString("auth_token", authToken).apply();
    }

    private void setQueryUrl(String queryUrl) {
        SharedPreferences prefs = getPreferences(this);
        prefs.edit().putString("query_url", queryUrl).apply();
        Log.d(MainActivity.class.getName(), "setQueryUrl: " + queryUrl);
    }

    /**
     * The country filter settings (#709): {@code enabled}, the allowed {@code countries} (ISO
     * region codes, the home country if none are stored yet) and the {@code home} country.
     */
    private java.util.Map<String, Object> getCountryFilter() {
        SharedPreferences prefs = getPreferences(this);
        String home = CountryFilter.homeCountry(this);
        java.util.Map<String, Object> data = new java.util.HashMap<>();
        data.put("enabled", prefs.getBoolean(CountryFilter.KEY_ENABLED, false));
        data.put("countries", CountryFilter.allowedCountries(prefs, home));
        data.put("home", home);
        return data;
    }

    private int getMinVotes() {
        SharedPreferences prefs = getPreferences(this);
        int value = prefs.getInt("min_votes", 4);
        Log.d(MainActivity.class.getName(), "getMinVotes: " + value);
        return value;
    }

    private void setMinVotes(int minVotes) {
        SharedPreferences prefs = getPreferences(this);
        prefs.edit().putInt("min_votes", minVotes).apply();
        Log.d(MainActivity.class.getName(), "setMinVotes: " + minVotes);
    }

    private boolean getBlockRanges() {
        SharedPreferences prefs = getPreferences(this);
        boolean value = prefs.getBoolean("block_ranges", true);
        Log.d(MainActivity.class.getName(), "getBlockRanges: " + value);
        return value;
    }

    private void setBlockRanges(boolean blockRanges) {
        SharedPreferences prefs = getPreferences(this);
        prefs.edit().putBoolean("block_ranges", blockRanges).apply();
        Log.d(MainActivity.class.getName(), "setBlockRanges: " + blockRanges);
    }

    private int getMinRangeVotes() {
        SharedPreferences prefs = getPreferences(this);
        int value = prefs.getInt("min_range_votes", 10);
        Log.d(MainActivity.class.getName(), "getMinRangeVotes: " + value);
        return value;
    }

    private void setMinRangeVotes(int minRangeVotes) {
        SharedPreferences prefs = getPreferences(this);
        prefs.edit().putInt("min_range_votes", minRangeVotes).apply();
        Log.d(MainActivity.class.getName(), "setMinRangeVotes: " + minRangeVotes);
    }

    private int getRetentionDays() {
        SharedPreferences prefs = getPreferences(this);
        int value = prefs.getInt("retention_days", RETENTION_DEFAULT);
        Log.d(MainActivity.class.getName(), "getRetentionDays: " + value);
        return value;
    }

    private void setRetentionDays(int retentionDays) {
        SharedPreferences prefs = getPreferences(this);
        prefs.edit().putInt("retention_days", retentionDays).apply();
        Log.d(MainActivity.class.getName(), "setRetentionDays: " + retentionDays);
    }

    private void setAppVersion(String appVersion) {
        SharedPreferences prefs = getPreferences(this);
        prefs.edit().putString("app_version", appVersion).apply();
        Log.d(MainActivity.class.getName(), "setAppVersion: " + appVersion);
    }

    /**
     * Gets the theme mode preference.
     * @return The theme mode: "system", "light", or "dark". Defaults to "system".
     */
    private String getThemeMode() {
        SharedPreferences prefs = getPreferences(this);
        String value = prefs.getString("theme_mode", "system");
        Log.d(MainActivity.class.getName(), "getThemeMode: " + value);
        return value;
    }

    /**
     * Sets the theme mode preference.
     * @param themeMode The theme mode to set: "system", "light", or "dark".
     */
    private void setThemeMode(String themeMode) {
        SharedPreferences prefs = getPreferences(this);
        prefs.edit().putString("theme_mode", themeMode).apply();
        Log.d(MainActivity.class.getName(), "setThemeMode: " + themeMode);
    }

    /**
     * Gets whether app notifications are enabled.
     * @return true if notifications are enabled, false otherwise. Defaults to true.
     */
    private boolean getNotificationsEnabled() {
        SharedPreferences prefs = getPreferences(this);
        boolean value = prefs.getBoolean("notifications_enabled", true);
        Log.d(MainActivity.class.getName(), "getNotificationsEnabled: " + value);
        return value;
    }

    /**
     * Sets whether app notifications are enabled.
     * @param enabled true to enable notifications, false to disable.
     */
    private void setNotificationsEnabled(boolean enabled) {
        SharedPreferences prefs = getPreferences(this);
        prefs.edit().putBoolean("notifications_enabled", enabled).apply();
        Log.d(MainActivity.class.getName(), "setNotificationsEnabled: " + enabled);
    }

    /**
     * Checks whether notifications are enabled in preferences.
     * @param context Application context
     * @return true if notifications are enabled, false otherwise.
     */
    private static boolean areNotificationsEnabled(Context context) {
        SharedPreferences prefs = getPreferences(context);
        return prefs.getBoolean("notifications_enabled", true);
    }

    /**
     * Gets whether the answerbot experimental feature is enabled.
     * @return true if answerbot is enabled, false otherwise. Defaults to false.
     */
    private boolean getAnswerbotEnabled() {
        SharedPreferences prefs = getPreferences(this);
        boolean value = prefs.getBoolean("answerbot_enabled", false);
        Log.d(MainActivity.class.getName(), "getAnswerbotEnabled: " + value);
        return value;
    }

    /**
     * Sets whether the answerbot experimental feature is enabled.
     * @param enabled true to enable answerbot, false to disable.
     */
    private void setAnswerbotEnabled(boolean enabled) {
        SharedPreferences prefs = getPreferences(this);
        prefs.edit().putBoolean("answerbot_enabled", enabled).apply();
        Log.d(MainActivity.class.getName(), "setAnswerbotEnabled: " + enabled);
    }

    /**
     * Gets the total count of blocked calls.
     */
    private int getBlockedCallsCount() {
        SharedPreferences prefs = getPreferences(this);
        return prefs.getInt("blocked_calls_count", 0);
    }

    /**
     * Increments the blocked calls counter.
     */
    private static void incrementBlockedCallsCount(Context context) {
        SharedPreferences prefs = getPreferences(context);
        int current = prefs.getInt("blocked_calls_count", 0);
        prefs.edit().putInt("blocked_calls_count", current + 1).apply();
    }

    /**
     * Gets the total count of suspicious calls (had votes but below threshold).
     */
    private int getInspectedSuspiciousCount() {
        SharedPreferences prefs = getPreferences(this);
        return prefs.getInt("suspicious_calls_count", 0);
    }

    /**
     * Increments the suspicious calls counter.
     */
    private static void incrementSuspiciousCallsCount(Context context) {
        SharedPreferences prefs = getPreferences(context);
        int current = prefs.getInt("suspicious_calls_count", 0);
        prefs.edit().putInt("suspicious_calls_count", current + 1).apply();
    }

    public static SharedPreferences getPreferences(Context context) {
        return context.getSharedPreferences("de.haumacher.phoneblock_mobile.Preferences", Context.MODE_PRIVATE);
    }

    private static final int REQUEST_PERMISSION_ID = 1;
    private MethodChannel.Result _requestPermissionResult;

    public boolean checkPermission() {
        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.Q) {
            RoleManager roleManager = (RoleManager) getSystemService(ROLE_SERVICE);
            return roleManager.isRoleHeld(RoleManager.ROLE_CALL_SCREENING);
        } else {
            // Older Android versions don't require this permission
            return true;
        }
    }

    public void requestPermission(MethodChannel.Result result) {
        Log.d(MainActivity.class.getName(), "requestPermission");

        if (android.os.Build.VERSION.SDK_INT >= android.os.Build.VERSION_CODES.Q) {
            _requestPermissionResult = result;
            RoleManager roleManager = (RoleManager) getSystemService(ROLE_SERVICE);
            Intent intent = roleManager.createRequestRoleIntent(RoleManager.ROLE_CALL_SCREENING);
            startActivityForResult(intent, REQUEST_PERMISSION_ID);
        } else {
            result.success(Boolean.TRUE);
        }
    }

    /** API level of Android 17, from which on {@link #LOCAL_NETWORK_PERMISSION} is enforced. */
    private static final int ANDROID_17 = 37;

    private static final String LOCAL_NETWORK_PERMISSION = "android.permission.ACCESS_LOCAL_NETWORK";

    private static final int REQUEST_LOCAL_NETWORK_ID = 2;
    private MethodChannel.Result _localNetworkResult;

    /**
     * Whether the app may talk to devices in the local network (the Fritz!Box). Before Android 17
     * the access is granted implicitly (issue #660).
     */
    private boolean checkLocalNetworkPermission() {
        if (Build.VERSION.SDK_INT < ANDROID_17) {
            return true;
        }
        return checkSelfPermission(LOCAL_NETWORK_PERMISSION) == PackageManager.PERMISSION_GRANTED;
    }

    /**
     * Asks the user for access to the local network; reports whether it is granted.
     */
    private void requestLocalNetworkPermission(MethodChannel.Result result) {
        if (checkLocalNetworkPermission()) {
            result.success(Boolean.TRUE);
            return;
        }
        if (_localNetworkResult != null) {
            // A request is already showing; a second dialog is not possible.
            result.success(Boolean.FALSE);
            return;
        }
        _localNetworkResult = result;
        requestPermissions(new String[] { LOCAL_NETWORK_PERMISSION }, REQUEST_LOCAL_NETWORK_ID);
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, @NonNull String[] permissions, @NonNull int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == REQUEST_LOCAL_NETWORK_ID && _localNetworkResult != null) {
            boolean granted = grantResults.length > 0 && grantResults[0] == PackageManager.PERMISSION_GRANTED;
            Log.d(MainActivity.class.getName(), "Local network access " + (granted ? "granted." : "denied."));
            _localNetworkResult.success(granted);
            _localNetworkResult = null;
        }
    }

    /**
     * Opens the contacts app's "new contact" screen with the given number pre-filled (issue #831).
     *
     * <p>The contacts app writes the contact, so this app needs no contacts permission.</p>
     *
     * @param phoneNumber the number to pre-fill
     * @return false if no app handles the request
     */
    private boolean openNewContact(String phoneNumber) {
        Intent intent = new Intent(android.provider.ContactsContract.Intents.Insert.ACTION);
        intent.setType(android.provider.ContactsContract.RawContacts.CONTENT_TYPE);
        intent.putExtra(android.provider.ContactsContract.Intents.Insert.PHONE, phoneNumber);
        try {
            startActivity(intent);
            return true;
        } catch (android.content.ActivityNotFoundException e) {
            Log.w(MainActivity.class.getName(), "No app to create a contact.", e);
            return false;
        }
    }

    /** Opens the system settings page of this app, where permissions can be granted. */
    private void openAppSettings() {
        Intent intent = new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
            Uri.fromParts("package", getPackageName(), null));
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        startActivity(intent);
    }

    @Override
    public void onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode == REQUEST_PERMISSION_ID) {
            if (_requestPermissionResult != null) {
                if (resultCode == android.app.Activity.RESULT_OK) {
                    Log.d(MainActivity.class.getName(), "Permission granted.");
                    _requestPermissionResult.success(Boolean.TRUE);
                } else {
                    Log.d(MainActivity.class.getName(), "Permission denied.");
                    _requestPermissionResult.success(Boolean.FALSE);
                }
                _requestPermissionResult = null;
            } else {
                Log.w(MainActivity.class.getName(), "Permission result received but no callback registered. " +
                        "This can happen if permission was granted to a different app or activity was recreated.");
            }
        }
    }
}