// Checks the web UI (main/web/index.html) hides the access protection
// section when token sign-in is off, i.e. behind Home Assistant ingress.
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
console.log('ingress_auth_hidden_js_check: all checks passed');
