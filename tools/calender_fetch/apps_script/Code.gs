const props = PropertiesService.getScriptProperties();
const TOKEN = props.getProperty('TOKEN');
const TIME_ZONE = 'Europe/Berlin';
const DAYS_AHEAD = 7;
const MAX_ITEMS = 4;
const HOLIDAY_CALENDAR_ID = 'de.german#holiday@group.v.calendar.google.com';
const BIRTHDAY_PATTERN = /\b(gb|geburtstag|bday)\b/i;
const FAMILY_CALENDAR_ID = props.getProperty('FAMILY_CALENDAR_ID');

const NRW_HOLIDAY_KEYS = [
  'neujahrstag', 'karfreitag', 'ostern', 'ostermontag', 'tag der arbeit',
  'christi himmelfahrt', 'pfingst', 'fronleichnam', 'deutschen einheit',
  'allerheiligen', 'weihnachtstag',
];
const OBSERVANCE_KEYS = [
  'advent', 'nikolaus', 'muttertag', 'vatertag',
  'valentinstag', 'rosenmontag', 'halloween', 'st. martin',
];
const WEEKDAYS = ['Mo', 'Di', 'Mi', 'Do', 'Fr', 'Sa', 'So'];

function doGet(e) {
  if (!e || !e.parameter || e.parameter.token !== TOKEN) {
    return jsonOutput_({ error: 'forbidden' });
  }

  const now = new Date();
  const end = new Date(now.getTime() + DAYS_AHEAD * 24 * 3600 * 1000);
  const today = dayNumber_(now);

  let events = [];
  events = events.concat(readCalendar_(CalendarApp.getCalendarById(FAMILY_CALENDAR_ID), 'calendar', now, end));
  events = events.concat(readCalendar_(CalendarApp.getCalendarById(HOLIDAY_CALENDAR_ID), 'holiday', now, end));
  events.sort((a, b) => a.start - b.start);

  const regular = uniqueByTitle_(events.filter(ev => ev.kind === 'calendar'));
  const special = events.filter(ev => ev.kind !== 'calendar');
  const items = regular.concat(special)
    .sort((a, b) => a.start - b.start)
    .slice(0, MAX_ITEMS)
    .map(ev => toItem_(ev, today));

  return jsonOutput_({ items: items });
}

function listCalendars() {
  CalendarApp.getAllCalendars().forEach(cal => {
    console.log(cal.getName() + ' | ' + cal.getId());
  });
}

function readCalendar_(calendar, source, from, to) {
  if (!calendar) return [];  // e.g. holiday calendar not in your calendar list
  const result = [];
  calendar.getEvents(from, to).forEach(ev => {
    const kind = classify_(source, ev.getTitle());
    if (!kind) return;
    result.push({
      start: ev.getStartTime(),
      allDay: ev.isAllDayEvent(),
      title: ev.getTitle(),
      kind: kind,
    });
  });
  return result;
}

function classify_(source, title) {
  const lower = title.toLowerCase();
  if (source === 'holiday') {
    if (NRW_HOLIDAY_KEYS.some(key => lower.includes(key))) return 'holiday';
    if (OBSERVANCE_KEYS.some(key => lower.includes(key))) return 'observance';
    return null;
  }
  return BIRTHDAY_PATTERN.test(title) ? 'birthday' : 'calendar';
}

function uniqueByTitle_(events) {
  const seen = {};
  return events.filter(ev => {
    if (seen[ev.title]) return false;
    seen[ev.title] = true;
    return true;
  });
}

function dayNumber_(date) {
  const parts = Utilities.formatDate(date, TIME_ZONE, 'yyyy-MM-dd').split('-').map(Number);
  return Date.UTC(parts[0], parts[1] - 1, parts[2]) / 86400000;
}

function toItem_(ev, today) {
  const daysUntil = Math.max(dayNumber_(ev.start) - today, 0);
  let day;
  if (daysUntil === 0) day = 'Heute';
  else if (daysUntil === 1) day = 'Morgen';
  else if (daysUntil < 7) day = WEEKDAYS[Number(Utilities.formatDate(ev.start, TIME_ZONE, 'u')) - 1];
  else day = Utilities.formatDate(ev.start, TIME_ZONE, 'dd.MM.');
  const time = ev.allDay ? '' : Utilities.formatDate(ev.start, TIME_ZONE, 'HH:mm');
  return {
    line1: (day + ' ' + time).trim(),
    full_title: ev.title,
    kind: ev.kind,
    date: Utilities.formatDate(ev.start, TIME_ZONE, 'yyyy-MM-dd'),
    days_until: daysUntil,
  };
}

function jsonOutput_(obj) {
  return ContentService.createTextOutput(JSON.stringify(obj))
    .setMimeType(ContentService.MimeType.JSON);
}

function testDoGet() {
  const fakeEvent = { parameter: { token: TOKEN } };
  const output = doGet(fakeEvent);
  console.log(output.getContent());
}