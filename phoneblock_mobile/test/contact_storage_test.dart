import 'dart:io';

import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:path/path.dart' as p;
import 'package:phoneblock_mobile/fritzbox/fritzbox_models.dart';
import 'package:phoneblock_mobile/fritzbox/fritzbox_storage.dart';
import 'package:phoneblock_mobile/logging/app_logger.dart';
import 'package:phoneblock_mobile/storage.dart';

import 'support/sqlite_channel.dart';

/// Issue #831: the target phonebook for "add contact" is remembered in the
/// Fritz!Box config (schema 17), and a written contact names all calls of its
/// number. All numbers are synthetic.
void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  late Directory dir;
  late SqliteChannel sqlite;
  const logChannel = MethodChannel('phoneblock/log');
  const secureStorageChannel = MethodChannel('plugins.it_nomads.com/flutter_secure_storage');

  // One directory for all tests: sqflite caches the databases path.
  setUpAll(() => dir = Directory.systemTemp.createTempSync('pb-831-'));
  tearDownAll(() => dir.deleteSync(recursive: true));

  setUp(() async {
    sqlite = SqliteChannel(dir)..install();
    final messenger = TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger;
    messenger.setMockMethodCallHandler(logChannel, (call) async => null);
    messenger.setMockMethodCallHandler(secureStorageChannel, (call) async => null);
    AppLogger.resetForTest();
    await AppLogger.instance.init();
  });

  tearDown(() async {
    await ScreenedCallsDatabase.resetForTest();
    sqlite.uninstall();
    for (final f in dir.listSync()) {
      f.deleteSync(recursive: true);
    }
  });

  ScreenedCall boxCall(String fritzboxId, {String phoneNumber = '+49301234567'}) => ScreenedCall(
        phoneNumber: phoneNumber,
        timestamp: DateTime.fromMillisecondsSinceEpoch(1795000000000),
        wasBlocked: false,
        votes: 0,
        source: CallSource.fritzbox,
        fritzboxId: fritzboxId,
        label: '0301234567',
      );

  test('schema 16 -> 17: no phonebook remembered, then one is stored', () async {
    final file = p.join(dir.path, 'screened_calls.db');
    SqliteChannel.runOnFile(file, [
      '''CREATE TABLE screened_calls (
        id INTEGER PRIMARY KEY AUTOINCREMENT, phoneNumber TEXT NOT NULL,
        timestamp INTEGER NOT NULL, wasBlocked INTEGER NOT NULL, votes INTEGER NOT NULL,
        votesWildcard INTEGER NOT NULL DEFAULT 0, rating TEXT, label TEXT, location TEXT,
        source TEXT NOT NULL DEFAULT 'mobile', duration INTEGER, device TEXT,
        fritzboxId TEXT UNIQUE, callType INTEGER, matchedWildcard TEXT,
        isPersonallyBlocked INTEGER NOT NULL DEFAULT 0, calledNumber TEXT)''',
      '''CREATE TABLE fritzbox_config (
        id INTEGER PRIMARY KEY CHECK (id = 1), host TEXT, fritzos_version TEXT,
        username TEXT, password TEXT, blocklist_mode TEXT DEFAULT 'none',
        answerbot_enabled INTEGER DEFAULT 0, answerbot_id INTEGER,
        last_fetch_timestamp INTEGER, blocklist_version TEXT, phonebook_id TEXT,
        sip_device_id TEXT, sip_username TEXT, country_code TEXT DEFAULT '49',
        intl_prefix TEXT DEFAULT '00', trunk_prefix TEXT DEFAULT '0',
        last_call_id INTEGER, log_known_callers INTEGER DEFAULT 1,
        call_list_filter TEXT, created_at INTEGER NOT NULL, updated_at INTEGER NOT NULL)''',
      "INSERT INTO fritzbox_config (id, host, last_call_id, created_at, updated_at) "
          "VALUES (1, 'fritz.box', 101, 1, 1)",
      'PRAGMA user_version = 16',
    ]);

    final config = await FritzBoxStorage.instance.getConfig();
    expect(config!.contactPhonebookId, isNull);
    expect(config.contactPhonebookName, isNull);
    expect(config.lastCallId, 101);
    expect(SqliteChannel.queryFile(file, 'PRAGMA user_version').single.values.single, 17);

    await FritzBoxStorage.instance
        .updateConfig(contactPhonebookId: 2, contactPhonebookName: 'Familie');
    final updated = (await FritzBoxStorage.instance.getConfig())!;
    expect((updated.contactPhonebookId, updated.contactPhonebookName), (2, 'Familie'));
    expect(updated.lastCallId, 101, reason: 'other settings kept');
  });

  test('a written contact names all calls of its number', () async {
    final db = ScreenedCallsDatabase.instance;
    await db.insertScreenedCall(boxCall('1'));
    await db.insertScreenedCall(boxCall('2'));
    await db.insertScreenedCall(boxCall('3', phoneNumber: '+4915123456789'));

    expect(await db.updateLabelByPhoneNumber('+49301234567', 'Max Muster'), 2);

    final labels = {
      for (final c in await db.getAllScreenedCalls()) c.fritzboxId: c.label,
    };
    expect(labels, {'1': 'Max Muster', '2': 'Max Muster', '3': '0301234567'});
  });
}
