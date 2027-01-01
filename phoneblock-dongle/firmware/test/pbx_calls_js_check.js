// Exercise the call list helpers from the actual web page.
'use strict';
const assert = require('assert').strict;
const fs = require('fs');
const path = require('path');
const html = fs.readFileSync(path.join(__dirname, '../main/web/index.html'), 'utf8');

function section(start, end) {
  const from = html.indexOf(start);
  const to = html.indexOf(end, from);
  assert(from >= 0 && to > from, start);
  return html.slice(from, to);
}

const helpers = new Function('calls', 'guest', 'tokenSet', 'pbAvailable', 's', 'esc', 'isKnownContact',
  html.match(/const PLAIN_NUMBER = .*;/)[0] +
  section('const looksDialable =', '// Log characterisation') +
  section('const SPAM_STATES =', '// When the call was:') +
  'return {numCell, linkToNumber, rowActions};');

for (const pbx_mode of [true, false, undefined]) {
  for (const guest of [true, false]) {
    for (const token of [true, false]) {
      const ui = helpers({pbx_mode}, guest, token, true, {auth: {readonly: true}}, String, () => false);
      for (const number of ['100', '123456', '+4917612345678']) {
        const allowed = !guest && (!pbx_mode || number.startsWith('+'));
        assert.equal(ui.linkToNumber(number, 'label').includes('<a '), allowed);
        for (const assessment of ['unknown', 'name_pattern']) {
          const cell = ui.numCell(number, '', assessment);
          assert.equal(cell.includes('<a '), allowed);
          if (!allowed) assert.equal(cell, number);
          const actions = ui.rowActions({number, assessment});
          assert.equal(!!actions.contact, allowed && assessment === 'unknown');
          assert.equal(!!actions.report, allowed && token && assessment === 'unknown');
          assert.equal(!!actions.whitelist, allowed && token && assessment === 'name_pattern');
        }
      }
    }
  }
}
