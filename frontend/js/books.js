// books.js - Add, Search, Delete and View All pages.
const validId = text => /^[0-9]{1,9}$/.test(text) && Number(text) > 0;
const NAMES = { array: 'Unsorted Array', avl: 'AVL Tree', hash: 'Hash Table' };

// Handles a form submit: blocks double clicks and shows any error.
function onSubmit(formId, action) {
  const form = $(formId);
  if (!form) return;
  form.addEventListener('submit', async event => {
    event.preventDefault();
    const button = form.querySelector('button');
    button.disabled = true;
    showMessage('');
    try { await action(form); }
    catch (e) { showMessage(e.message, 'error'); }
    button.disabled = false;
  });
}

function readId() {
  const text = $('id').value.trim();
  if (!validId(text)) throw new Error('Enter a Book ID: a whole number from 1 to 999999999.');
  return Number(text);
}

// ---- Add page ----
onSubmit('add-form', async form => {
  const book = { id: readId() };
  for (const field of ['title', 'author', 'category']) {
    book[field] = $(field).value.trim();
    if (!book[field]) throw new Error(`Please enter the ${field}.`);
  }
  await api('/api/books', 'POST', book);
  form.reset();
  showMessage(`"${book.title}" (ID ${book.id}) was added to all three structures.`, 'success');
});

// ---- Update page ----
onSubmit('update-form', async form => {
  const id = readId();
  const book = {};
  for (const field of ['title', 'author', 'category']) {
    book[field] = $(field).value.trim();
    if (!book[field]) throw new Error(`Please enter the ${field}.`);
  }
  const result = await api(`/api/books/${id}`, 'PUT', book);
  form.reset();
  showMessage(result.message, 'success');
});

// ---- Search page ----
onSubmit('search-form', async () => {
  const result = $('result');
  result.hidden = true;
  const id = readId();
  const structure = $('structure').value;
  const time = ns => `${NAMES[structure]} search time: ${ns.toFixed(1)} ns (average of 1,000 repeats)`;
  let data;
  try {
    data = await api(`/api/books/${id}?structure=${structure}`);
  } catch (e) {
    if (e.data && e.data.timeNs !== undefined) throw new Error(`${e.message}. ${time(e.data.timeNs)}`);
    throw e;
  }
  const list = el('dl');
  const b = data.book;
  [['Book ID', b.id], ['Title', b.title], ['Author', b.author], ['Category', b.category], ['Status', b.status]]
    .forEach(([k, v]) => list.append(el('dt', k), el('dd', v)));
  result.replaceChildren(el('h2', 'Book found'), list, el('div', time(data.timeNs), 'message'));
  result.hidden = false;
});

// ---- Delete page ----
onSubmit('delete-form', async form => {
  const id = readId();
  const { book } = await api(`/api/books/${id}`);
  if (!confirm(`Delete "${book.title}" by ${book.author} (ID ${id})?\nThis cannot be undone.`)) {
    showMessage('Deletion cancelled.');
    return;
  }
  const data = await api(`/api/books/${id}`, 'DELETE');
  form.reset();
  showMessage(data.message, 'success');
});

// ---- View All page ----
async function loadBooks() {
  try {
    const data = await api(`/api/books?structure=${$('structure').value}`);
    $('count').textContent = `Total records: ${data.total}`;
    const rows = data.books.map(book => {
      const cell = el('td');
      const next = book.status === 'Available' ? 'Issued' : 'Available';
      const button = el('button', next === 'Issued' ? 'Issue' : 'Return', 'btn small');
      button.addEventListener('click', async () => {
        button.disabled = true;
        showMessage('');
        try {
          await api(`/api/books/${book.id}/status`, 'PUT', { status: next });
          await loadBooks();
        } catch (e) {
          showMessage(e.message, 'error');
          button.disabled = false;
        }
      });
      cell.appendChild(button);
      return bookRow(book, cell);
    });
    $('books').replaceChildren(...(rows.length ? rows : [emptyRow(6, 'The library is empty.')]));
  } catch (e) {
    showMessage(e.message, 'error');
  }
}
if ($('books')) {
  $('structure').addEventListener('change', loadBooks);
  loadBooks();
}
