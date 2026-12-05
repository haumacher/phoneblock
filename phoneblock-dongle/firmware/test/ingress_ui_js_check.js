// Checks the web UI (main/web/index.html) works behind Home Assistant
// ingress, where the page lives below a mount path:
// - the access protection section is hidden when token sign-in is off;
// - fetch() uses relative URLs only, so requests stay below the mount
//   path instead of reaching the Home Assistant server itself.
// Run by `make test` when node is on PATH.
'use strict';
const fs = require('fs');
const path = require('path');
const html = fs.readFileSync(path.join(__dirname, '../main/web/index.html'), 'utf8');

const show = html.indexOf("authSec.style.display = '';");
const hide = html.indexOf("if (!tokenSignin) authSec.style.display = 'none';");
if (show < 0) throw new Error('authSec is no longer shown in index.html');
if (hide < 0) { console.error('FAIL authSec is not hidden when !tokenSignin'); process.exit(1); }
if (hide < show) { console.error('FAIL authSec is hidden before it is shown'); process.exit(1); }

const absolute = html.split('\n')
  .map((line, i) => [i + 1, line])
  .filter(([, line]) => /fetch\(\s*['"`]\//.test(line));
if (absolute.length) {
  for (const [no, line] of absolute) console.error(`FAIL absolute fetch URL at index.html:${no}: ${line.trim()}`);
  process.exit(1);
}
console.log('ingress_ui_js_check: all checks passed');
