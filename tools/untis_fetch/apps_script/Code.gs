// WebUntis proxy for the ESP32: login, TOTP and timetable run here,
// the ESP only sends ?name=<account>&token=<TOKEN>.
//
// Script properties (Project settings -> Script properties):
//   TOKEN                       shared secret, same value as UNTIS_TOKEN on the ESP
//   <name>_host, <name>_school  e.g. ronja_host = your-school.webuntis.com
//   <name>_user, <name>_secret  Untis Mobile user and Base32 key
//
// Deploy as web app: execute as "Me", access "Anyone".

const props = PropertiesService.getScriptProperties();
const TIME_ZONE = 'Europe/Berlin';
const MAX_DAYS = 10;
const USER_CACHE_SECONDS = 6 * 3600;

function doGet(e) {
  const p = (e && e.parameter) || {};
  if (!props.getProperty('TOKEN') || p.token !== props.getProperty('TOKEN')) {
    return jsonOutput_({ error: 'forbidden' });
  }
  const name = String(p.name || '').toLowerCase();
  const ctx = {
    name: name,
    host: props.getProperty(name + '_host'),
    school: props.getProperty(name + '_school'),
    user: props.getProperty(name + '_user'),
    secret: props.getProperty(name + '_secret'),
  };
  if (!name || !ctx.host || !ctx.school || !ctx.user || !ctx.secret) {
    return jsonOutput_({ error: 'unknown account' });
  }
  try {
    return jsonOutput_(nextSchoolStart_(ctx));
  } catch (err) {
    return jsonOutput_({ error: String(err && err.message || err) });
  }
}

function jsonOutput_(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj))
    .setMimeType(ContentService.MimeType.JSON);
}

// Converts unsigned bytes to the signed bytes Apps Script expects
function signed_(bytes) {
  return bytes.map(function (b) { return b > 127 ? b - 256 : b; });
}

function base32Decode_(s) {
  const alpha = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ234567';
  const out = [];
  let bits = 0, buf = 0;
  for (const c of s.replace(/[= ]/g, '').toUpperCase()) {
    const v = alpha.indexOf(c);
    if (v < 0) throw new Error('bad secret');
    buf = ((buf << 5) | v) & 0xFFFF;
    bits += 5;
    if (bits >= 8) {
      bits -= 8;
      out.push((buf >> bits) & 0xFF);
    }
  }
  return out;
}

function totp_(secret, nowMs) {
  let counter = Math.floor(nowMs / 30000);
  const msg = new Array(8).fill(0);
  for (let i = 7; i >= 0; i--) {
    msg[i] = counter % 256;
    counter = Math.floor(counter / 256);
  }
  const h = Utilities.computeHmacSignature(Utilities.MacAlgorithm.HMAC_SHA_1,
      signed_(msg), signed_(base32Decode_(secret))).map(function (b) { return b & 0xFF; });
  const o = h[19] & 0x0F;
  const bin = ((h[o] & 0x7F) << 24) | (h[o + 1] << 16) | (h[o + 2] << 8) | h[o + 3];
  return bin % 1000000;
}

function auth_(ctx) {
  const now = Date.now();
  return { clientTime: now, user: ctx.user, otp: totp_(ctx.secret, now) };
}

function rpc_(ctx, method, params) {
  const url = 'https://' + ctx.host + '/WebUntis/jsonrpc_intern.do?m=' + method +
              '&school=' + encodeURIComponent(ctx.school) + '&v=i2.2';
  const res = UrlFetchApp.fetch(url, {
    method: 'post',
    contentType: 'application/json',
    headers: { 'User-Agent': 'Untis/5.0' },
    muteHttpExceptions: true,
    payload: JSON.stringify({ id: 'esp', jsonrpc: '2.0', method: method, params: [params] }),
  });
  const body = JSON.parse(res.getContentText());
  if (body.error) throw new Error(method + ': ' + (body.error.message || 'error'));
  return body.result;
}

function getUser_(ctx) {
  const cache = CacheService.getScriptCache();
  const key = 'user_' + ctx.name + '_' + ctx.host + '_' + ctx.school;
  const hit = cache.get(key);
  if (hit) return JSON.parse(hit);
  const r = rpc_(ctx, 'getUserData2017', { auth: auth_(ctx) });
  const u = { id: r.userData.elemId, type: r.userData.elemType, ts: r.masterData.timeStamp };
  if (!u.id || !u.type) throw new Error('login failed');
  cache.put(key, JSON.stringify(u), USER_CACHE_SECONDS);
  return u;
}

// Returns { kind: 'ok' | 'none' | 'cancelled', start, end, startCancelled, endCancelled }
function fetchDay_(ctx, u, dateNum) {
  const params = { id: u.id, type: u.type, startDate: dateNum, endDate: dateNum,
                   masterDataTimestamp: u.ts };
  let r;
  try {
    params.auth = auth_(ctx);
    r = rpc_(ctx, 'getTimetable2017', params);
  } catch (err) {
    Utilities.sleep(1500);
    params.auth = auth_(ctx);  // fresh OTP and clientTime
    r = rpc_(ctx, 'getTimetable2017', params);
  }
  const periods = (r && r.timetable && r.timetable.periods) || [];
  let start = '', end = '', planStart = '', planEnd = '';
  for (const per of periods) {
    const sd = per.startDateTime || '', ed = per.endDateTime || '';  // 2026-11-26T08:15Z (local)
    if (sd.length < 16 || ed.length < 16) continue;
    const s = sd.substr(11, 5), e = ed.substr(11, 5);
    if (!planStart || s < planStart) planStart = s;
    if (!planEnd || e > planEnd) planEnd = e;
    if ((per.is || []).some(function (f) { return String(f).indexOf('CANCEL') >= 0; })) continue;
    if (!start || s < start) start = s;
    if (!end || e > end) end = e;
  }
  if (start) {
    return { kind: 'ok', start: start, end: end,
             startCancelled: start !== planStart, endCancelled: end !== planEnd };
  }
  if (planEnd) return { kind: 'cancelled', end: planEnd };
  return { kind: 'none' };
}

// Same rules as the former untis::nextSchoolStart() on the ESP
function nextSchoolStart_(ctx) {
  const u = getUser_(ctx);
  const now = new Date();
  const nowHM = Utilities.formatDate(now, TIME_ZONE, 'HH:mm');
  for (let i = 0; i < MAX_DAYS; i++) {
    const day = new Date(now.getTime() + i * 86400000);
    const weekday = Utilities.formatDate(day, TIME_ZONE, 'u');  // 1 = Monday ... 7 = Sunday
    if (weekday === '6' || weekday === '7') continue;
    const date = Utilities.formatDate(day, TIME_ZONE, 'yyyy-MM-dd');
    const r = fetchDay_(ctx, u, parseInt(Utilities.formatDate(day, TIME_ZONE, 'yyyyMMdd'), 10));

    if (i === 0) {
      if (r.kind === 'none') continue;                           // nothing today
      if (r.kind === 'cancelled' && nowHM >= r.end) continue;    // cancelled day is over
    }
    if (r.kind !== 'ok') return { valid: false, isToday: i === 0, date: date };
    if (i === 0 && nowHM >= r.end) continue;                     // school day already over
    return { valid: true, isToday: i === 0, date: date, start: r.start, end: r.end,
             startCancelled: r.startCancelled, endCancelled: r.endCancelled };
  }
  return { valid: false, isToday: false, date: '' };
}

// Run in the editor to check one account without deploying
function testRonja() {
  Logger.log(doGet({ parameter: { name: 'ronja', token: props.getProperty('TOKEN') } }).getContent());
}
