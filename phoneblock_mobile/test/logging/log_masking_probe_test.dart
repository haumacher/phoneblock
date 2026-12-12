import 'package:flutter_test/flutter_test.dart';
import 'package:phoneblock_mobile/logging/log_masking.dart';

/// Probe for #872: masking composed with log lines the app really writes
/// next to the secrets — call-check URLs with hashes, phone numbers, the
/// CardDAV setup line, a multi-line stack trace. Secrets go, the rest stays
/// byte for byte. All values are synthetic.
void main() {
  test('call check with hashed number and bearer header', () {
    const line = 'GET https://phoneblock.net/phoneblock/api/check-prefix'
        '?sha1=0123456789abcdef0123456789abcdef01234567&format=json '
        'headers={Authorization: Bearer pbt_TESTTOKEN0000000000, '
        'User-Agent: PhoneBlockMobile/1.4.0}';
    expect(
        maskSecrets(line),
        'GET https://phoneblock.net/phoneblock/api/check-prefix'
        '?sha1=0123456789abcdef0123456789abcdef01234567&format=json '
        'headers={Authorization: Bearer ***, '
        'User-Agent: PhoneBlockMobile/1.4.0}');
  });

  test('lines without secrets are unchanged', () {
    const lines = [
      'Screened call saved: +49 30 1234567 (blocked, 12 votes)',
      'configureCardDav url=https://phoneblock.net/phoneblock/contacts/ user=00000000-0000-4000-8000-000000000000',
      'Authorization header missing, retrying login',
      'Considered: 3 numbers, inside=2, sessions=1',
      'TR-064 http://fritz.box:49000/upnp/control/x_contact: 401',
    ];
    for (final l in lines) {
      expect(maskSecrets(l), l, reason: l);
    }
  });

  test('stack trace with a token in one frame', () {
    const trace = 'ClientException: Connection closed, '
        'uri=https://phoneblock.net/phoneblock/mobile/response?loginToken=pbt_TESTTOKEN0000000000%2B\n'
        '#0      IOClient.send (package:http/src/io_client.dart:96:7)\n'
        '#1      verify (package:phoneblock_mobile/main.dart:870:5)';
    final masked = maskSecrets(trace);
    expect(masked.contains('TESTTOKEN'), isFalse, reason: masked);
    expect(masked.split('\n').length, 3);
    expect(masked.split('\n').skip(1).join('\n'), trace.split('\n').skip(1).join('\n'));
  });

  test('Fritz!Box login URL: SID and password masked, user kept', () {
    expect(
        maskSecrets('GET http://fritz.box/login_sid.lua?username=admin&password=geheim123&sid=0123456789abcdef'),
        'GET http://fritz.box/login_sid.lua?username=admin&password=***&sid=***');
  });
}
