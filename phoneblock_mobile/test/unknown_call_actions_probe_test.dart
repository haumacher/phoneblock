import 'package:flutter_test/flutter_test.dart';
import 'package:phoneblock_mobile/unknown_call_actions.dart';

/// Probe for #831: the server's number label lists every country that shares
/// a dialling code ("(US, CA, AG) …" for +1, "(RU, KZ) …" for +7). Such a
/// label is still a number, not a contact name.
void main() {
  test('multi-country shortcut labels are numbers, not names', () {
    expect(isContactName('(US, CA, AG) 212 5550100'), isFalse);
    expect(isContactName('(RU, KZ) 495 1234567'), isFalse);
    expect(isContactName('(GB, GG, IM, JE) 20 79460000'), isFalse);
    expect(isContactName('(CH) 44 1234567'), isFalse);
  });

  test('real names stay names', () {
    expect(isContactName('Max Muster'), isTrue);
    expect(isContactName('(DE) Firma Muster'), isTrue);
    expect(isContactName('Ärztehaus'), isTrue);
  });
}
