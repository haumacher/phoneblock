import 'package:flutter_test/flutter_test.dart';
import 'package:phoneblock_mobile/logging/log_masking.dart';

/// Issue #872: no access token, password or session ID in the log.
///
/// All secrets are synthetic.
void main() {
  const token = 'pbt_TESTTOKEN0000000000+/AbC';

  group('PhoneBlock tokens', () {
    test('a bare token is masked', () {
      expect(maskSecrets('Token received (/phoneblock/mobile/response): $token'),
          'Token received (/phoneblock/mobile/response): pbt_***');
    });

    test('a URL-encoded token is masked', () {
      expect(maskSecrets('pbt_TESTTOKEN0000000000%2B%2FAbC done'),
          'pbt_*** done');
    });

    test('a token in a URL parameter is masked', () {
      expect(
          maskSecrets(
              'GET https://example.invalid/phoneblock/mobile/response?loginToken=$token&state=x'),
          'GET https://example.invalid/phoneblock/mobile/response?loginToken=***&state=x');
    });

    test('a token without the pbt_ prefix in a token parameter is masked', () {
      expect(maskSecrets('/cb?token=OLDTOKEN123&x=1'), '/cb?token=***&x=1');
      expect(maskSecrets('/cb?access_token=OLDTOKEN123'), '/cb?access_token=***');
      expect(maskSecrets('/cb?authToken=OLDTOKEN123'), '/cb?authToken=***');
    });
  });

  group('headers', () {
    test('Bearer authorization is masked', () {
      expect(maskSecrets('Authorization: Bearer $token'),
          'Authorization: Bearer ***');
      expect(maskSecrets('Authorization: Bearer OLDTOKEN123'),
          'Authorization: Bearer ***');
    });

    test('a header map is masked', () {
      expect(
          maskSecrets(
              "{'Authorization': 'Bearer OLDTOKEN123', 'Accept-Language': 'de'}"),
          "{'Authorization': 'Bearer ***', 'Accept-Language': 'de'}");
      expect(maskSecrets('{Authorization: Basic dXNlcjpwYXNz, Accept: */*}'),
          '{Authorization: Basic ***, Accept: */*}');
    });

    test('a bearer token outside a header is masked', () {
      expect(maskSecrets('sending Bearer OLDTOKEN123 to server'),
          'sending Bearer *** to server');
    });
  });

  group('passwords and sessions', () {
    test('query and form parameters are masked', () {
      expect(maskSecrets('/api/dynip?user=u&passwd=geheim1&ip4=1.2.3.4'),
          '/api/dynip?user=u&passwd=***&ip4=1.2.3.4');
      expect(maskSecrets('/login_sid.lua?logout=1&sid=0123456789abcdef'),
          '/login_sid.lua?logout=1&sid=***');
      expect(maskSecrets('/page;jsessionid=ABCDEF0123?x=1'),
          '/page;jsessionid=***?x=1');
      expect(maskSecrets('password=geheim1'), 'password=***');
    });

    test('JSON values are masked', () {
      expect(
          maskSecrets('{"login":"user1","password": "geheim1","session":"S1"}'),
          '{"login":"user1","password": "***","session":"***"}');
      expect(maskSecrets('{"sipPassword":"geheim1"}'), '{"sipPassword":"***"}');
    });

    test('Dart map values are masked', () {
      expect(maskSecrets('{login: user1, password: geheim1}'),
          '{login: user1, password: ***}');
    });

    test('Fritz!Box SID in XML is masked', () {
      expect(maskSecrets('<SessionInfo><SID>0123456789abcdef</SID></SessionInfo>'),
          '<SessionInfo><SID>***</SID></SessionInfo>');
    });

    test('user info in URLs is masked', () {
      expect(maskSecrets('https://user1:geheim1@fritz.box/x'),
          'https://user1:***@fritz.box/x');
    });
  });

  group('text without secrets', () {
    test('is unchanged', () {
      const lines = [
        'GET https://phoneblock.net/phoneblock/api/account -> 200',
        'BlocklistSync: No auth token, skipping sync',
        'Login response received (/phoneblock/mobile/response), token present',
        'Settings - minVotes: 4, blockRanges: true',
        '_getOnlinePhonebooks: [0] name="PhoneBlock" url="https://phoneblock.net/phoneblock/contacts/" serviceId="carddav" status=1',
        'considered=3 consid=4',
        '#3 VerifyLoginState.initState (package:phoneblock_mobile/main.dart:2966:5)',
      ];
      for (final line in lines) {
        expect(maskSecrets(line), line);
      }
    });

    test('masking is idempotent', () {
      const text = 'Authorization: Bearer $token ?loginToken=$token password: x';
      final once = maskSecrets(text);
      expect(once, isNot(contains('TESTTOKEN')));
      expect(maskSecrets(once), once);
    });
  });
}
