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
  clock: 'M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18zM12 7v5l3 3',
  menu: 'M3 6h18M3 12h18M3 18h18',
  sun: 'M12 3v2M12 19v2M3 12h2M19 12h2M5.64 5.64l1.42 1.42M16.94 16.94l1.42 1.42M5.64 18.36l1.42-1.42M16.94 7.06l1.42-1.42M16 12a4 4 0 1 1-8 0 4 4 0 0 1 8 0Z',
  moon: 'M20.5 14.5A8.5 8.5 0 0 1 9.5 3.5 8.5 8.5 0 1 0 20.5 14.5Z'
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
function bookRow(book, extra, showBorrower = false) {
  const row = el('tr');
  [book.id, book.title, book.author, book.category].forEach(v => row.appendChild(el('td', v)));
  const status = el('td');
  status.appendChild(el('span', book.status, 'badge ' + book.status));
  row.appendChild(status);
  if (showBorrower) {
    const borrower = book.studentName && book.studentId
      ? `${book.studentName} (ID: ${book.studentId})`
      : book.status === 'Issued' ? 'Not recorded' : '-';
    row.appendChild(el('td', borrower));
  }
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

const sidebar = $('sidebar');
sidebar.setAttribute('aria-label', 'Main navigation');
const sidebarToggle = el('button');
sidebarToggle.type = 'button';
sidebarToggle.className = 'icon-button sidebar-toggle';
sidebarToggle.setAttribute('aria-controls', 'sidebar');
sidebarToggle.setAttribute('aria-expanded', 'true');
sidebarToggle.setAttribute('aria-label', 'Close navigation');
sidebarToggle.innerHTML = icon('menu');

let sidebarOpen = true;
function setSidebarOpen(open) {
  sidebarOpen = open;
  sidebar.classList.toggle('closed', !open);
  sidebar.setAttribute('aria-hidden', String(!open));
  sidebar.inert = !open;
  document.body.classList.toggle('sidebar-closed', !open);
  sidebarToggle.setAttribute('aria-expanded', String(open));
  sidebarToggle.setAttribute('aria-label', open ? 'Close navigation' : 'Open navigation');
}

sidebarToggle.addEventListener('click', () => setSidebarOpen(!sidebarOpen));

const appHeader = el('header', undefined, 'app-header');
const headerInner = el('div', undefined, 'app-header-inner');
const appBrand = el('a', undefined, 'app-brand');
appBrand.href = 'index.html';
appBrand.setAttribute('aria-label', 'Smart Library home');
appBrand.innerHTML = `${icon('book')}<span><strong>Smart Library</strong><small>Management System</small></span>`;

const themeToggle = el('button', undefined, 'theme-toggle');
themeToggle.type = 'button';

function setTheme(theme, save = false) {
  document.documentElement.dataset.theme = theme;
  const nextTheme = theme === 'dark' ? 'light' : 'dark';
  themeToggle.replaceChildren(
    el('span', undefined, 'theme-icon'),
    el('span', nextTheme === 'dark' ? 'Dark Mode' : 'Light Mode', 'theme-label')
  );
  themeToggle.querySelector('.theme-icon').innerHTML = icon(nextTheme === 'dark' ? 'moon' : 'sun');
  themeToggle.setAttribute('aria-label', `Switch to ${nextTheme} mode`);
  themeToggle.setAttribute('title', `Switch to ${nextTheme} mode`);
  if (save) localStorage.setItem('smartlibrary-theme', theme);
  window.dispatchEvent(new Event('themechange'));
}

themeToggle.addEventListener('click', () => {
  const current = document.documentElement.dataset.theme === 'dark' ? 'dark' : 'light';
  setTheme(current === 'dark' ? 'light' : 'dark', true);
});
setTheme(document.documentElement.dataset.theme === 'dark' ? 'dark' : 'light');

headerInner.append(sidebarToggle, appBrand, themeToggle);
appHeader.appendChild(headerInner);
document.body.insertBefore(appHeader, sidebar);

const footer = el('footer', undefined, 'app-footer');
footer.append(
  el('span', 'Smart Library Management System'),
  el('span', `© ${new Date().getFullYear()} Smart Library`)
);
document.querySelector('main').appendChild(footer);
