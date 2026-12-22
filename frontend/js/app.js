// app.js - shared by every page: sidebar, icons, API calls and small helpers.
const ICONS = {
  home: 'M3 11 12 3l9 8M5 10v10h14V10',
  plus: 'M12 5v14M5 12h14',
  search: 'M11 4a7 7 0 1 0 0 14 7 7 0 0 0 0-14zM20 20l-4-4',
  trash: 'M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13',
  edit: 'M12 20h9M16.5 3.5a2.1 2.1 0 0 1 3 3L8 18l-4 1 1-4Z',
  list: 'M8 6h12M8 12h12M8 18h12M4 6h.01M4 12h.01M4 18h.01',
  chart: 'M4 20V4M4 20h16M8 16v-5M13 16V7M18 16v-8',
  book: 'M4 5a2 2 0 0 1 2-2h13v16H6a2 2 0 0 0-2 2zM4 19V5',
  check: 'M4 12l5 5L20 6',
  clock: 'M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18zM12 7v5l3 3'
};
const PAGES = [
  ['index.html', 'home', 'Dashboard'], ['add-book.html', 'plus', 'Add Book'],
  ['update-book.html', 'edit', 'Update Book'],
  ['search-book.html', 'search', 'Search Book'], ['delete-book.html', 'trash', 'Delete Book'],
  ['books.html', 'list', 'View All Books'], ['performance.html', 'chart', 'Performance']
];

const icon = name =>
  `<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true"><path d="${ICONS[name]}"/></svg>`;

const $ = id => document.getElementById(id);

// Creates an element. Text is set with textContent, so book titles can never run as HTML.
function el(tag, text, className) {
  const node = document.createElement(tag);
  if (text !== undefined) node.textContent = text;
  if (className) node.className = className;
  return node;
}

function showMessage(text, type = '') {
  const box = $('message');
  box.textContent = text;
  box.className = 'message ' + type;
  box.hidden = !text;
}

// All communication with the C++ server goes through this function.
async function api(path, method = 'GET', body) {
  const options = { method };
  if (body) {
    options.headers = { 'Content-Type': 'application/json' };
    options.body = JSON.stringify(body);
  }
  let response;
  try {
    response = await fetch(path, options);
  } catch {
    throw new Error('Cannot reach the C++ server. Start it, then open http://localhost:8080');
  }
  const data = await response.json().catch(() => ({}));
  if (!response.ok) {
    const error = new Error(data.error || `Request failed (${response.status})`);
    error.data = data;
    error.status = response.status;
    throw error;
  }
  return data;
}

// One table row for a book. 'extra' is an optional cell (used for the button).
function bookRow(book, extra) {
  const row = el('tr');
  [book.id, book.title, book.author, book.category].forEach(v => row.appendChild(el('td', v)));
  const status = el('td');
  status.appendChild(el('span', book.status, 'badge ' + book.status));
  row.appendChild(status);
  if (extra) row.appendChild(extra);
  return row;
}

function emptyRow(columns, text) {
  const row = el('tr');
  const cell = el('td', text);
  cell.colSpan = columns;
  row.appendChild(cell);
  return row;
}

$('sidebar').innerHTML = `<div class="brand">${icon('book')} Smart Library</div>` +
  PAGES.map(([file, name, label]) =>
    `<a href="${file}" class="${document.body.dataset.page === file ? 'active' : ''}">${icon(name)}<span>${label}</span></a>`
  ).join('');
document.querySelectorAll('[data-icon]').forEach(n => n.innerHTML = icon(n.dataset.icon));
