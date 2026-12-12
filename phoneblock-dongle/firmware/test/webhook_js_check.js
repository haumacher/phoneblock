// Checks the web UI's webhook field (#843, main/web/index.html, the
// <webhook-lib> block): several URLs, one per line, round-trip between the
// field and /api/status; a refused line is named, whether the page or the
// firmware refuses it; each test event result gets its text. Run by
// `make test` when node is on PATH.
'use strict';
const fs = require('fs');
const path = require('path');
const html = fs.readFileSync(path.join(__dirname, '../main/web/index.html'), 'utf8');
const m = html.match(/<webhook-lib>([\s\S]*?)\/\/ <\/webhook-lib>/);
if (!m) throw new Error('no <webhook-lib> block in index.html');

const lib = new Function(m[1] +
  'return {webhookParse, webhookRefusal, webhookSavedUrls, webhookTestResult};')();

let fail = 0;
const check = (got, want, what) => {
  const g = JSON.stringify(got), w = JSON.stringify(want);
  if (g !== w){ fail++; console.error('FAIL ' + what + '\n  got:  ' + g + '\n  want: ' + w); }
};

// Parsing the field.
check(lib.webhookParse(''), {urls: [], send: ''}, 'empty field: webhook off');
check(lib.webhookParse('http://a/1'), {urls: ['http://a/1'], send: 'http://a/1'},
  'single URL');
check(lib.webhookParse(' http://a/1 \r\n\r\nhttp://b:1880/2\nhttp://[fd00::10]/3\n\n'),
  {urls: ['http://a/1', 'http://b:1880/2', 'http://[fd00::10]/3'],
   send: 'http://a/1\n\nhttp://b:1880/2\nhttp://[fd00::10]/3'},
  'three URLs, blanks and CRLF dropped, blank lines kept so line numbers match');
check(lib.webhookParse('http://a/1\nhttp://b/2\n\nhttp://c/3\nhttp://d/4'),
  {error: 'status.webhook.err.many', line: 5}, 'a fourth URL names its line');
check(lib.webhookParse('http://a/1\nhttps://b/2'),
  {error: 'status.webhook.err.https', line: 2}, 'https names its line');
check(lib.webhookParse('http://a/1\n\nnot a url'),
  {error: 'status.webhook.err.url', line: 3}, 'garbage names its line');
const longest = 'http://h/' + 'a'.repeat(127 - 9);
check(lib.webhookParse(longest).urls, [longest], 'URL at the length limit');
check(lib.webhookParse('http://a/1\n' + longest + 'a'),
  {error: 'status.webhook.err.long', line: 2}, 'one character over the limit');

// The firmware's refusal (web.c) names the line too.
check(lib.webhookRefusal('Invalid: webhook_url line 4 (more than 3 URLs). Nothing was saved.'),
  {error: 'status.webhook.err.many', line: 4}, 'firmware refuses a fourth URL');
check(lib.webhookRefusal('Invalid: webhook_url line 2 (a plain http URL, at most 127 characters). Nothing was saved.'),
  {error: 'status.webhook.err.url', line: 2}, 'firmware refuses line 2');
check(lib.webhookRefusal('Invalid: hostname (...). Nothing was saved.'), null,
  'another refusal is not the webhook\'s');
check(lib.webhookRefusal(undefined), null, 'no message');

// Round trip with /api/status: the field is prefilled with the saved URLs.
const saved = lib.webhookSavedUrls({url: 'http://a/1', urls: ['http://a/1', 'http://b/2']});
check(saved, ['http://a/1', 'http://b/2'], 'urls from /api/status');
check(lib.webhookParse(saved.join('\n')).urls, saved, 'prefilled field parses back');
check(lib.webhookSavedUrls({url: 'http://old/'}), ['http://old/'],
  'firmware before #843 reports only url');
check(lib.webhookSavedUrls({url: '', urls: []}), [], 'webhook off');
check(lib.webhookSavedUrls(undefined), [], 'no webhook object');

// The test event results (/api/webhook/test).
check(lib.webhookTestResult({ok: true, result: 'accepted', status: 204}),
  {key: 'status.webhook.test.accepted', ok: true, params: {status: 204}}, 'accepted');
check(lib.webhookTestResult({ok: false, result: 'http', status: 500}),
  {key: 'status.webhook.test.http', ok: false, params: {status: 500}}, 'HTTP error');
check(lib.webhookTestResult({ok: false, result: 'unreachable', status: 0}).key,
  'status.webhook.test.unreachable', 'unreachable');
check(lib.webhookTestResult({ok: false, result: 'not_local', status: 0}).key,
  'status.webhook.test.not_local', 'not in the home network');
check(lib.webhookTestResult({ok: false, code: 'no_url'}).key,
  'status.webhook.test.none', 'URL no longer saved');
check(lib.webhookTestResult(null).key, 'status.webhook.test.failed',
  'no answer from the dongle');

// Every key the block uses exists in the German source.
const arb = JSON.parse(fs.readFileSync(
  path.join(__dirname, '../i18n/l10n/ui/ui_de.arb'), 'utf8'));
for (const k of new Set(m[1].match(/status\.webhook\.[a-z_.]+/g)))
  if (!(k in arb)){ fail++; console.error('FAIL missing ARB key ' + k); }

if (fail){ console.error('webhook_js_check: ' + fail + ' failure(s)'); process.exit(1); }
console.log('webhook_js_check: all checks passed');
