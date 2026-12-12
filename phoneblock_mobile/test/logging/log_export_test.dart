import 'dart:io';

import 'package:flutter_test/flutter_test.dart';
import 'package:path/path.dart' as p;
import 'package:phoneblock_mobile/logging/log_export.dart';

/// Issue #872: log entries stored before masking existed must not leak the
/// token when the log is shown or shared.
///
/// All tokens are synthetic.
void main() {
  late Directory logDir;

  /// An entry as written by app versions before #872.
  const oldEntry = '2026-12-01 10:00:00,000 INFO  [main.dart:852] - '
      'Token received (/phoneblock/mobile/response): pbt_TESTTOKEN0000000000';
  const plainEntry = '2026-12-01 10:00:01,000 INFO  [main.dart:2971] - login successful';

  setUp(() async {
    logDir = await Directory.systemTemp.createTemp('pb-log-export-test');
  });

  tearDown(() async {
    await logDir.delete(recursive: true);
  });

  test('a shared log with an old entry does not contain the token', () async {
    await File(p.join(logDir.path, 'app.log.1')).writeAsString('$oldEntry\n');
    await File(p.join(logDir.path, 'app.log')).writeAsString('$plainEntry\n');

    final copies = await writeMaskedLogCopies(logDir.path);

    expect(copies.map((f) => p.basename(f.path)), ['app.log.1', 'app.log']);
    for (final copy in copies) {
      expect(p.dirname(copy.path), p.join(logDir.path, logShareDirName));
      expect(await copy.readAsString(), isNot(contains('TESTTOKEN')));
    }
    expect(await copies.first.readAsString(),
        contains('Token received (/phoneblock/mobile/response): pbt_***'));
    expect(await copies.last.readAsString(), '$plainEntry\n');

    // The original is left to the native logger.
    expect(await File(p.join(logDir.path, 'app.log.1')).readAsString(),
        '$oldEntry\n');
  });

  test('the shown log does not contain the token', () async {
    final file = File(p.join(logDir.path, 'app.log'));
    await file.writeAsString('$oldEntry\n$plainEntry\n');

    final text = await readMaskedLog(file);

    expect(text, isNot(contains('TESTTOKEN')));
    expect(text, contains(plainEntry));
  });

  test('only existing log files are copied, earlier exports are removed',
      () async {
    final shareDir = Directory(p.join(logDir.path, logShareDirName));
    await shareDir.create();
    final stale = File(p.join(shareDir.path, 'phoneblock-log-old.txt'));
    await stale.writeAsString('header');
    await File(p.join(logDir.path, 'app.log')).writeAsString('$oldEntry\n');

    final copies = await writeMaskedLogCopies(logDir.path);

    expect(copies.map((f) => p.basename(f.path)), ['app.log']);
    expect(await stale.exists(), isFalse);
  });
}
