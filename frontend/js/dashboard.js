// dashboard.js - statistics cards and recently added books.
async function loadDashboard() {
  try {
    const stats = await api('/api/stats');
    ['total', 'available', 'issued'].forEach(key => $(key).textContent = stats[key]);
    $('recent').replaceChildren(...(stats.recent.length
      ? stats.recent.map(b => bookRow(b))
      : [emptyRow(5, 'No books yet. Use Add New Book to create one.')]));
  } catch (e) {
    showMessage(e.message, 'error');
  }
}
loadDashboard();
