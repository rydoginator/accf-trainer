'use strict';
const $ = id => document.getElementById(id);
const statuses = [ 'untested', 'pass', 'fail', 'blocked' ];
const fields = [ 'version', 'build', 'region', 'platform', 'tester' ];
let cases = [];
const cards = new Map();
function make(tag, text, cls) {
    const e = document.createElement(tag);
    if (text !== undefined)
        e.textContent = text;
    if (cls)
        e.className = cls;
    return e;
}
async function api(path, options) {
    const r = await fetch(path, options);
    const v = await r.json();
    if (!r.ok)
        throw new Error(v.error || 'Request failed');
    return v;
}
function render() {
    let group = null;
    for (const c of cases) {
        if (group !== c.group) {
            group = c.group;
            $('cases').append(make('h2', group, 'group-title'));
        }
        const box = make('article', undefined, 'panel case');
        box.dataset.status = 'untested';
        const top = make('div', undefined, 'case-top');
        top.append(make('h3', c.title));
        const status = make('select');
        status.setAttribute('aria-label', c.title + ' result');
        for (const v of statuses) {
            const o = make('option', v[0].toUpperCase() + v.slice(1));
            o.value = v;
            status.append(o);
        }
        status.addEventListener('change', () => {
            box.dataset.status = status.value;
            update();
        });
        top.append(status);
        box.append(top, make('p', c.steps, 'muted'));
        const notes = make('div', undefined, 'notes');
        const record = {box, status};
        for (const [key, label] of [[ 'expected', 'Expected behavior' ], [ 'actual', 'Actual behavior' ],
                                    [ 'repro', 'Reproduction steps / notes' ]]) {
            const l = make('label', label), t = make('textarea');
            t.maxLength = 4000;
            l.append(t);
            notes.append(l);
            record[key] = t;
        }
        box.append(notes);
        $('cases').append(box);
        cards.set(c.id, record);
    }
    update();
}
function update() {
    const tally = {untested : 0, pass : 0, fail : 0, blocked : 0}, filter = $('filter').value;
    for (const [id, r] of cards) {
        tally[r.status.value]++;
        r.box.hidden = filter !== 'all' && r.status.value !== filter;
    }
    $('progressText').textContent = `${cases.length - tally.untested} / ${cases.length} recorded · ${
        tally.pass} passed · ${tally.fail} failed · ${tally.blocked} blocked · ${tally.untested} untested`;
    $('meter').replaceChildren();
    for (const s of ['pass', 'fail', 'blocked']) {
        const e = make('span', undefined, s);
        e.style.width = (100 * tally[s] / Math.max(1, cases.length)) + '%';
        $('meter').append(e);
    }
}
function payload() {
    return {
        meta : Object.fromEntries(fields.map(k => [k, $(k).value])),
        results : [...cards ].map(([ id, r ]) => ({
                                      id,
                                      status : r.status.value,
                                      expected : r.expected.value,
                                      actual : r.actual.value,
                                      repro : r.repro.value
                                  }))
    };
}
function feedback(t) {
    $('message').textContent = t;
}
async function history() {
    const items = await api('/api/sessions');
    $('history').replaceChildren();
    if (!items.length) {
        $('history').append(make('p', 'No saved sessions.', 'muted'));
        return;
    }
    for (const s of items) {
        const row = make('div', undefined, 'session');
        const text = make('div');
        text.append(make('strong', `v${s.version} · ${s.region} · ${s.build}`),
                    make('p',
                         `${s.platform} · ${s.passed} passed / ${s.failed} failed / ${
                             s.blocked} blocked · ${new Date(s.created).toLocaleString()}`,
                         'muted'));
        const b = make('button', 'Open');
        b.addEventListener('click', async () => {
            try {
                const data = await api('/api/session?id=' + s.id);
                for (const k of fields)
                    $(k).value = data.meta[k] || '';
                for (const r of cards.values()) {
                    r.status.value = 'untested';
                    r.box.dataset.status = 'untested';
                    for (const k of ['expected', 'actual', 'repro'])
                        r[k].value = '';
                }
                for (const x of data.results) {
                    const r = cards.get(x.id);
                    if (!r)
                        continue;
                    r.status.value = x.status;
                    r.box.dataset.status = x.status;
                    for (const k of ['expected', 'actual', 'repro'])
                        r[k].value = x[k] || '';
                }
                update();
                feedback(`Opened session #${s.id}. Saving creates a separate session.`);
                window.scrollTo({top : 0, behavior : 'smooth'});
            } catch (e) {
                feedback(e.message);
            }
        });
        row.append(text, b);
        $('history').append(row);
    }
}
$('filter').addEventListener('change', update);
$('refresh').addEventListener('click', () => history().catch(e => feedback(e.message)));
$('save').addEventListener('click', async () => {
    try {
        const v = await api('/api/sessions', {
            method : 'POST',
            headers : {'Content-Type' : 'application/json'},
            body : JSON.stringify(payload())
        });
        feedback('Saved session #' + v.id + '.');
        await history();
    } catch (e) {
        feedback(e.message);
    }
});
$('export').addEventListener('click', () => {
    const blob = new Blob([ JSON.stringify(payload(), null, 2) ], {type : 'application/json'});
    const a = make('a');
    a.href = URL.createObjectURL(blob);
    a.download = `accf-trainer-qc-${$('region').value}.json`;
    a.click();
    URL.revokeObjectURL(a.href);
});
(async () => {
    try {
        const data = await api('/api/cases');
        cases = data.cases;
        $('version').value = data.version;
        render();
        await history();
    } catch (e) {
        feedback(e.message);
    }
})();
