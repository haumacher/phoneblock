import 'dart:io';

import 'package:path/path.dart' as p;

import 'log_masking.dart';

/// The log files in the log directory, oldest first.
const List<String> logFileNames = ['app.log.1', 'app.log'];

/// Name of the subdirectory of the log directory that holds the copies
/// handed to the share sheet.
const String logShareDirName = 'share';

/// Reads the log file [file] with all secrets masked.
///
/// The files may contain entries that were written before secrets were masked
/// on write (or by native code), so the masking is applied again here.
Future<String> readMaskedLog(File file) async {
  return maskSecrets(await file.readAsString());
}

/// Writes masked copies of the existing log files of [logDir] to the share
/// directory below it and returns them, oldest first.
///
/// The share directory is emptied first, so copies (and headers) of earlier
/// exports do not pile up. The original files are not changed, the native
/// logger keeps appending to them.
Future<List<File>> writeMaskedLogCopies(String logDir) async {
  final shareDir = await _prepareLogShareDir(logDir);
  final result = <File>[];
  for (final name in logFileNames) {
    final source = File(p.join(logDir, name));
    if (!await source.exists()) continue;
    final copy = File(p.join(shareDir.path, name));
    await copy.writeAsString(await readMaskedLog(source));
    result.add(copy);
  }
  return result;
}

/// Creates the (empty) share directory below [logDir].
Future<Directory> _prepareLogShareDir(String logDir) async {
  final shareDir = Directory(p.join(logDir, logShareDirName));
  if (await shareDir.exists()) {
    await shareDir.delete(recursive: true);
  }
  await shareDir.create(recursive: true);
  return shareDir;
}
