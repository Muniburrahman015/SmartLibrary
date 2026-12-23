// performance.js - runs the C++ benchmark and draws tables, charts and the matrix.
const KEYS = ['array', 'avl', 'hash'];
const NAMES = { array: 'Unsorted Array', avl: 'AVL Tree', hash: 'Hash Table' };
const OPS = [['insert', 'Insertion'], ['search', 'Searching'],
             ['update', 'Updating'], ['delete', 'Deletion']];
const CRITERIA = [['Execution Efficiency', 30], ['Memory Efficiency', 20], ['Scalability', 20],
                  ['Requirement Suitability', 20], ['Implementation Complexity', 10]];
let latest = null;

const num = x => x.toLocaleString('en-US', { maximumFractionDigits: x < 10 ? 2 : x < 100 ? 1 : 0 });

function table(headers, rows) {
  const t = el('table');
  const head = t.createTHead().insertRow();
  headers.forEach(h => head.appendChild(el('th', h)));
  const body = t.createTBody();
  rows.forEach(cells => {
    const tr = body.insertRow();
    cells.forEach(c => tr.appendChild(el('td', c)));
  });
  return t;
}

// A line chart on a canvas with logarithmic x and y axes.
function drawChart(canvas, sizes, series) {
  const width = canvas.clientWidth, height = canvas.clientHeight, ratio = window.devicePixelRatio || 1;
  canvas.width = width * ratio;
  canvas.height = height * ratio;
  const g = canvas.getContext('2d');
  const styles = getComputedStyle(document.documentElement);
  g.scale(ratio, ratio);
  g.font = '12px Segoe UI, sans-serif';

  const values = series.flatMap(s => s.values).map(v => Math.max(v, 0.01));
  const low = Math.floor(Math.log10(Math.min(...values)));
  const high = Math.max(low + 1, Math.ceil(Math.log10(Math.max(...values))));
  const left = 72, right = width - 24, top = 10, bottom = height - 28;
  const first = Math.log10(sizes[0]), span = Math.log10(sizes[sizes.length - 1]) - first;
  const x = n => left + 14 + (Math.log10(n) - first) / span * (right - left - 28);
  const y = v => bottom - (Math.log10(Math.max(v, 0.01)) - low) / (high - low) * (bottom - top);

  g.strokeStyle = styles.getPropertyValue('--chart-grid').trim();
  g.fillStyle = styles.getPropertyValue('--chart-text').trim();
  g.textAlign = 'right';
  for (let p = low; p <= high; p++) {
    g.beginPath(); g.moveTo(left, y(10 ** p)); g.lineTo(right, y(10 ** p)); g.stroke();
    g.fillText(num(10 ** p), left - 8, y(10 ** p) + 4);
  }
  g.textAlign = 'center';
  sizes.forEach(n => g.fillText(n.toLocaleString('en-US'), x(n), height - 8));

  series.forEach(s => {
    g.strokeStyle = g.fillStyle = s.color;
    g.lineWidth = 2.5;
    g.beginPath();
    s.values.forEach((v, i) => i ? g.lineTo(x(sizes[i]), y(v)) : g.moveTo(x(sizes[i]), y(v)));
    g.stroke();
    s.values.forEach((v, i) => { g.beginPath(); g.arc(x(sizes[i]), y(v), 4, 0, 2 * Math.PI); g.fill(); });
  });
}

function drawCharts() {
  if (!latest) return;
  const sizes = latest.sizes.map(s => s.records);
  const colors = Object.fromEntries(KEYS.map(key =>
    [key, getComputedStyle(document.documentElement).getPropertyValue(`--chart-${key}`).trim()]));
  const lines = value => KEYS.map(k => ({ color: colors[k], values: latest.sizes.map(s => value(s[k], s.records)) }));
  OPS.forEach(([op]) => drawChart($('chart-' + op), sizes, lines(d => d[op].perOpNs)));
  drawChart($('chart-memory'), sizes, lines((d, n) => d.memoryBytes / n));
}

function drawTables() {
  const blocks = OPS.map(([op, label]) => {
    const rows = latest.sizes.flatMap(s => KEYS.map(k => {
      const d = s[k][op];
      return [s.records.toLocaleString('en-US'), NAMES[k], num(d.operations), num(d.medianUs),
              `${num(d.minUs)} - ${num(d.maxUs)}`, num(d.stddevUs), num(d.perOpNs)];
    }));
    const wrap = el('div', undefined, 'table-wrap');
    wrap.append(el('h3', label), table(['Records', 'Structure', 'Operations', 'Median batch (µs)',
      'Min - Max (µs)', 'Std. dev. (µs)', 'Per operation (ns)'], rows));
    return wrap;
  });
  $('tables').replaceChildren(...blocks);
}

function drawMatrix() {
  const m = latest.matrix;
  const best = Math.max(...KEYS.map(k => m[k].score));
  const winners = KEYS.filter(k => best - m[k].score < 1e-9);
  const rows = CRITERIA.map(([name, weight], i) => [name, weight + '%',
    ...KEYS.map(k => `${m[k].ratings[i]} / 5  →  ${(weight * m[k].ratings[i] / 500).toFixed(3)}`)]);
  rows.push(['Total score', '100%', ...KEYS.map(k => m[k].score.toFixed(3))]);
  const t = table(['Criterion (rating → weighted)', 'Weight', ...KEYS.map(k => NAMES[k])], rows);
  t.tBodies[0].rows[rows.length - 1].className = 'winner';
  $('matrix').replaceChildren(...t.childNodes);

  const largest = latest.sizes[latest.sizes.length - 1].records.toLocaleString('en-US');
  $('recommendation').textContent = winners.length > 1
    ? `Tie between ${winners.map(k => NAMES[k]).join(' and ')} (${best.toFixed(3)}).`
    : `Recommended data structure: ${NAMES[winners[0]]} (score ${best.toFixed(3)}).`;

  const list = (label, f) => `${label}: ` + KEYS.map(k => `${NAMES[k]} ${f(m[k])}`).join('; ') + '.';
  $('reasons').replaceChildren(...[
    list(`Execution (measured at ${largest} records): geometric mean of insert, search, update and delete time compared with the fastest`, d => num(d.timeRatio) + '×') + ' Rating 5 up to 1.5×, 4 up to 3×, 3 up to 10×, 2 up to 100×, else 1.',
    list('Memory (measured with sizeof; excludes allocator overhead and long-string storage): bytes per record', d => num(d.bytesPerRecord)) + ' Rating 5 within 10% of the smallest, 4 within 25%, 3 within 50%, 2 within 100%, else 1.',
    list('Scalability (measured): average growth exponent k of search, update and delete time, where time grows like n^k', d => d.growth.toFixed(2)) + ' Rating 5 up to 0.15, 4 up to 0.35, 3 up to 0.6, 2 up to 0.85, else 1.',
    'Requirement suitability (judgement): AVL 5, fast ID operations and sorted display; Hash 4, fast ID operations but no sorted order; Array 2, linear search and delete.',
    'Implementation complexity (judgement, 5 = simplest): Array 5; Hash 4, hashing, chaining and resizing; AVL 2, rotations and recursive rebalancing.'
  ].map(text => el('li', text)));
}

function show(data) {
  latest = data;
  $('results').hidden = false;
  drawTables();
  drawMatrix();
  drawCharts();
}

async function loadLive() {
  const s = await api('/api/stats');
  const card = (title, lines) => {
    const d = el('div');
    d.append(el('h3', title), ...lines.map(l => el('p', l)));
    return d;
  };
  $('live').replaceChildren(
    card('Unsorted Array', [`Records: ${s.array.size}`, `Capacity: ${s.array.capacity}`,
      `All three in sync: ${s.inSync ? 'Yes' : 'NO'}`]),
    card('AVL Tree', [`Records: ${s.avl.size}`, `Height: ${s.avl.height}`, `Root balance factor: ${s.avl.rootBalance}`]),
    card('Hash Table', [`Records: ${s.hash.size}`, `Buckets: ${s.hash.buckets}`,
      `Load factor: ${s.hash.loadFactor.toFixed(3)}`,
      `Longest chain: ${s.hash.longestChain}, collisions: ${s.hash.collisions}`]));
}

$('run').addEventListener('click', async () => {
  const sizes = [...document.querySelectorAll('#sizes input:checked')].map(i => Number(i.value));
  if (sizes.length < 2) return showMessage('Choose at least two sizes.', 'error');
  $('run').disabled = true;
  showMessage('Running real C++ benchmarks. Please keep this page open...');
  try {
    const data = await api('/api/benchmark', 'POST', { sizes });
    show(data);
    showMessage(data.saved ? 'Benchmark finished.' : 'Benchmark finished, but the results could not be saved.', 'success');
  } catch (e) {
    showMessage(e.message, 'error');
  }
  $('run').disabled = false;
});

window.addEventListener('resize', drawCharts);
window.addEventListener('themechange', drawCharts);
loadLive().catch(e => showMessage(e.message, 'error'));
api('/api/benchmark/results').then(show).catch(e => {
  if (e.status !== 404 || e.message !== 'No benchmark has been run yet')
    showMessage(e.message, 'error');
});
