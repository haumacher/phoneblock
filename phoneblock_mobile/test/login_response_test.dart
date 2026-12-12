import 'package:flutter/services.dart';
import 'package:flutter_test/flutter_test.dart';
import 'package:phoneblock_mobile/logging/app_logger.dart';
import 'package:phoneblock_mobile/main.dart';

/// Issue #872: the login response that returns to the app must not write the
/// access token to the log.
///
/// The token is synthetic.
void main() {
  TestWidgetsFlutterBinding.ensureInitialized();

  const channel = MethodChannel('phoneblock/log');
  const token = 'pbt_TESTTOKEN0000000000';
  final logged = <String>[];

  setUp(() async {
    logged.clear();
    TestDefaultBinaryMessengerBinding.instance.defaultBinaryMessenger
        .setMockMethodCallHandler(channel, (call) async {
      if (call.method == 'log') {
        final args = call.arguments as Map<Object?, Object?>;
        logged.add([args['msg'], args['error'], args['stack']]
            .whereType<String>()
            .join('\n'));
      }
      return null;
    });
    AppLogger.resetForTest();
    await AppLogger.instance.init();
  });

  test('login with a token: verifies it, the log does not contain it', () {
    final page = loginResponsePage(Uri.parse(
        'https://phoneblock.net/phoneblock/mobile/response?loginToken=$token'));

    expect(page, isA<VerifyLogin>());
    expect((page as VerifyLogin).token, token);
    expect(logged, hasLength(1));
    expect(logged.single, contains('token present'));
    expect(logged.single, isNot(contains('TESTTOKEN')));
  });

  test('login without a token: fails, the log says so', () {
    final page = loginResponsePage(
        Uri.parse('https://phoneblock.net/phoneblock/mobile/response'));

    expect(page, isA<LoginFailed>());
    expect(logged.single, contains('token missing'));
  });

  test('login with an empty token: fails', () {
    final page = loginResponsePage(Uri.parse(
        'https://phoneblock.net/phoneblock/mobile/response?loginToken='));

    expect(page, isA<LoginFailed>());
    expect(logged.single, contains('token missing'));
  });
}
