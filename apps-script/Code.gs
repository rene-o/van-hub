/**
 * Van hub -> Google Sheets receiver.
 * Setup (once):
 *  1. Create a Google Sheet. Extensions -> Apps Script. Replace Code.gs with this file. Save.
 *  2. Project Settings (gear) -> Script properties -> add TOKEN = a long random string.
 *  3. Deploy -> New deployment -> type "Web app"; Execute as: Me; Who has access: Anyone. Deploy, allow access.
 *  4. Copy the Web app URL (ends in /exec) and the TOKEN into the hub's Settings page.
 * Sheets "Power", "Climate" and "Events" are created on first data; new columns are added as they appear.
 * Times are written as real dates and shown in the spreadsheet's time zone (File -> Settings).
 */
const SHEET_NAMES = { power: 'Power', climate: 'Climate', events: 'Events' };
const FIRST_COLS = ['time', 'name', 'type', 'state', 'alarm'];
const DROP = ['s', 't', 'b', 'up'];
const CHECK_LAST = 1000;  // rows looked back for repeats

function doPost(e) {
  const lock = LockService.getScriptLock();
  lock.waitLock(25000);
  try {
    const body = JSON.parse(e.postData.contents);
    const token = PropertiesService.getScriptProperties().getProperty('TOKEN');
    if (!token || body.token !== token) return reply({ ok: false, error: 'bad token' });
    const groups = {};
    for (const r of body.rows || []) {
      let t = '';
      if (r.t) t = new Date(r.t * 1000);
      else if (r.b === body.boot && body.boot_epoch) t = new Date((body.boot_epoch + r.up / 1000) * 1000);
      const row = { time: t };
      for (const k of Object.keys(r)) if (!DROP.includes(k)) row[k] = r[k];
      const name = SHEET_NAMES[r.s] || 'Other';
      (groups[name] = groups[name] || []).push(row);
    }
    const ss = SpreadsheetApp.getActiveSpreadsheet();
    let n = 0;
    for (const name of Object.keys(groups)) n += append(ss, name, groups[name]);
    return reply({ ok: true, n: n });
  } catch (err) {
    return reply({ ok: false, error: String(err) });
  } finally {
    lock.releaseLock();
  }
}

function append(ss, name, rows) {
  const sh = ss.getSheetByName(name) || ss.insertSheet(name);
  const lastCol = sh.getLastColumn();
  const header = lastCol ? sh.getRange(1, 1, 1, lastCol).getValues()[0].map(String) : [];
  let changed = false;
  const keys = FIRST_COLS.slice();
  rows.forEach(r => Object.keys(r).forEach(k => { if (!keys.includes(k)) keys.push(k); }));
  for (const k of keys) if (!header.includes(k)) { header.push(k); changed = true; }
  if (changed) {
    sh.getRange(1, 1, 1, header.length).setValues([header]).setFontWeight('bold');
    sh.setFrozenRows(1);
  }
  // The hub sends rows again when Google's confirmation got lost: skip row_ids that are already here.
  const idCol = header.indexOf('row_id') + 1, last = sh.getLastRow();
  if (idCol && last > 1) {
    const from = Math.max(2, last - CHECK_LAST + 1);
    const have = new Set(sh.getRange(from, idCol, last - from + 1, 1).getValues().map(v => String(v[0])));
    rows = rows.filter(r => !have.has(String(r.row_id)));
    if (!rows.length) return 0;
  }
  // text that could be read as a formula or number stays text
  const values = rows.map(r => header.map(h => {
    const v = r[h];
    if (v === undefined || v === null) return '';
    return typeof v === 'string' && (h === 'row_id' || /^[=+@-]/.test(v)) ? "'" + v : v;
  }));
  sh.getRange(sh.getLastRow() + 1, 1, values.length, header.length).setValues(values);
  return values.length;
}

function reply(o) {
  return ContentService.createTextOutput(JSON.stringify(o)).setMimeType(ContentService.MimeType.JSON);
}

function doGet() {
  return reply({ ok: true, info: 'van hub endpoint; POST only' });
}
