/// Masking of secrets (access tokens, passwords, session IDs) in log text.
///
/// Applied to every entry written through `AppLogger` and again to the log
/// files when they are shown or shared, so that entries written before the
/// masking existed (or by native code) do not leak a secret either.
library;

/// Replacement for a masked value.
const String logMask = '***';

/// Parameter names whose values are secret: everything ending in `token`,
/// `password`, `passwd` or `secret` (`loginToken`, `auth_token`,
/// `dyndnsPassword`, ...) and the usual session and key names.
const String _secretKey = r'(?:[A-Za-z0-9_]*(?:token|password|passwd|secret)'
    r'|pwd|sid|session|session_?id|jsessionid|api_?key)';

/// Characters that cannot be part of an identifier: a key must not be the
/// tail of a longer name (`considered=` must not match `sid`).
const String _noIdentBefore = r'(?<![A-Za-z0-9_])';

final List<_Rule> _rules = [
  // Authorization header in any notation: "Authorization: Bearer x",
  // "'Authorization': 'Basic x'", "authorization=x".
  _Rule(
    RegExp(r'\b(Authorization["' "'" r']?\s*[:=]\s*["' "'" r']?)'
        r'(?!(?:(?:Bearer|Basic|Digest|Token)\s+)?\*\*\*)'
        r'(?:(Bearer|Basic|Digest|Token)\s+)?[^\s"' "'" r',;}\]]+',
        caseSensitive: false),
    (m) => '${m[1]}${m[2] != null ? '${m[2]} ' : ''}$logMask',
  ),

  // A bearer token outside of a header notation.
  _Rule(
    RegExp(r'\b(Bearer)\s+[A-Za-z0-9._~+/=%-]+', caseSensitive: false),
    (m) => '${m[1]} $logMask',
  ),

  // PhoneBlock API tokens: "pbt_" followed by (possibly URL-encoded) base64.
  _Rule(
    RegExp(r'\bpbt_[A-Za-z0-9+/=%_-]+'),
    (m) => 'pbt_$logMask',
  ),

  // JSON: "loginToken": "x"
  _Rule(
    RegExp('"($_secretKey)"(\\s*:\\s*)"[^"]*"', caseSensitive: false),
    (m) => '"${m[1]}"${m[2]}"$logMask"',
  ),

  // XML: <SID>x</SID> (Fritz!Box login_sid.lua)
  _Rule(
    RegExp('<($_secretKey)>[^<]*</', caseSensitive: false),
    (m) => '<${m[1]}>$logMask</',
  ),

  // Query, form or path parameters: ?loginToken=x, &sid=x, ;jsessionid=x
  _Rule(
    RegExp('$_noIdentBefore($_secretKey)=(?!\\*\\*\\*)[^&?\\s#"\',;<>)\\]}]+',
        caseSensitive: false),
    (m) => '${m[1]}=$logMask',
  ),

  // Dart maps and plain text: {password: x}, token: x
  _Rule(
    RegExp(
        '$_noIdentBefore($_secretKey)(\\s*:\\s*)(?!\\*\\*\\*)'
        '(?:"[^"]*"|\'[^\']*\'|[^\\s,;)\\]}]+)',
        caseSensitive: false),
    (m) => '${m[1]}${m[2]}$logMask',
  ),

  // User info in URLs: https://user:password@host
  _Rule(
    RegExp(r'(\b[a-z][a-z0-9+.-]*://[^/\s:@]+:)[^@\s/]+@',
        caseSensitive: false),
    (m) => '${m[1]}$logMask@',
  ),
];

/// Returns [text] with all secrets recognized by the rules above replaced by
/// [logMask]. Text without secrets is returned unchanged.
String maskSecrets(String text) {
  var result = text;
  for (final rule in _rules) {
    result = result.replaceAllMapped(rule.pattern, rule.replace);
  }
  return result;
}

class _Rule {
  final RegExp pattern;
  final String Function(Match) replace;
  const _Rule(this.pattern, this.replace);
}
