// Notes+ phone side.
// Keeps a copy of every note in the phone's storage, including notes later
// deleted on the watch (those become "archived"), and shows them all on the
// app's settings page so they can be read and copied out.

var STORE_KEY = 'notesplus_v1';
var CMD = { READY: 1, BEGIN: 2, NOTE: 3, END: 4 };

var pending = null;

function loadStore() {
  try {
    var s = JSON.parse(localStorage.getItem(STORE_KEY));
    if (s && typeof s === 'object') return s;
  } catch (e) {}
  return {};
}

function saveStore(store) {
  localStorage.setItem(STORE_KEY, JSON.stringify(store));
}

// Apply a complete snapshot of the watch's notes.
function mergeSnapshot(list) {
  var store = loadStore();
  var now = Date.now();
  var seen = {};
  list.forEach(function (n) {
    var id = String(n.time);
    seen[id] = true;
    store[id] = { id: id, time: n.time, text: n.text, onWatch: true, archivedAt: null };
  });
  Object.keys(store).forEach(function (id) {
    if (!seen[id] && store[id].onWatch) {
      store[id].onWatch = false;
      store[id].archivedAt = now;
    }
  });
  saveStore(store);
}

function sendReady(attempt) {
  Pebble.sendAppMessage({ Cmd: CMD.READY }, null, function () {
    if (attempt < 3) setTimeout(function () { sendReady(attempt + 1); }, 1500);
  });
}

Pebble.addEventListener('ready', function () {
  sendReady(0);
});

Pebble.addEventListener('appmessage', function (e) {
  var p = e.payload || {};
  if (p.Cmd === CMD.BEGIN) {
    pending = [];
  } else if (p.Cmd === CMD.NOTE && pending) {
    pending.push({ time: p.Time, text: p.Text || '' });
  } else if (p.Cmd === CMD.END && pending) {
    mergeSnapshot(pending);   // only commit complete snapshots
    pending = null;
  }
});


// ---------------------------------------------------------------------------
// Localisation for the settings page. Language follows the watch, falling
// back to the phone. To add a language, add a block here.
// ---------------------------------------------------------------------------
var STRINGS = {
  en: {
    copyAll: 'Copy all', showText: 'Show as plain text', hideText: 'Hide plain text',
    onWatch: 'On your watch', phoneOnly: 'Saved on phone only',
    hint: 'Deleted from the watch, kept here. Tap Remove, then Save, to drop them for good.',
    emptyWatch: 'No notes synced yet. Open the app on your watch once with the phone connected.',
    nothing: 'Nothing here.', copy: 'Copy', copied: 'Copied \u2713',
    copyFail: 'Copy failed, select below', remove: 'Remove', undo: 'Undo',
    close: 'Close', save: 'Save'
  },
  fr: {
    copyAll: 'Tout copier', showText: 'Afficher en texte brut', hideText: 'Masquer le texte brut',
    onWatch: 'Sur la montre', phoneOnly: 'Seulement sur le t\u00e9l\u00e9phone',
    hint: 'Supprim\u00e9es de la montre, conserv\u00e9es ici. Touchez Retirer, puis Enregistrer, pour les effacer d\u00e9finitivement.',
    emptyWatch: 'Aucune note synchronis\u00e9e. Ouvrez l\u2019app sur la montre avec le t\u00e9l\u00e9phone connect\u00e9.',
    nothing: 'Rien ici.', copy: 'Copier', copied: 'Copi\u00e9 \u2713',
    copyFail: '\u00c9chec, s\u00e9lectionnez ci-dessous', remove: 'Retirer', undo: 'Annuler',
    close: 'Fermer', save: 'Enregistrer'
  },
  de: {
    copyAll: 'Alle kopieren', showText: 'Als reinen Text zeigen', hideText: 'Text ausblenden',
    onWatch: 'Auf der Uhr', phoneOnly: 'Nur auf dem Telefon',
    hint: 'Auf der Uhr gelöscht, hier aufbewahrt. Tippe auf Entfernen und dann auf Speichern, um sie endgültig zu löschen.',
    emptyWatch: 'Noch keine Notizen synchronisiert. Öffne die App einmal auf der Uhr, während das Telefon verbunden ist.',
    nothing: 'Nichts hier.', copy: 'Kopieren', copied: 'Kopiert \u2713',
    copyFail: 'Kopieren fehlgeschlagen, unten markieren', remove: 'Entfernen', undo: 'Rückgängig',
    close: 'Schließen', save: 'Speichern'
  },
  es: {
    copyAll: 'Copiar todo', showText: 'Mostrar como texto', hideText: 'Ocultar texto',
    onWatch: 'En el reloj', phoneOnly: 'Solo en el teléfono',
    hint: 'Eliminadas del reloj, guardadas aquí. Toca Quitar y luego Guardar para borrarlas definitivamente.',
    emptyWatch: 'Aún no hay notas sincronizadas. Abre la app en el reloj con el teléfono conectado.',
    nothing: 'Nada por aquí.', copy: 'Copiar', copied: 'Copiado \u2713',
    copyFail: 'Error al copiar, selecciona abajo', remove: 'Quitar', undo: 'Deshacer',
    close: 'Cerrar', save: 'Guardar'
  },
  it: {
    copyAll: 'Copia tutto', showText: 'Mostra come testo', hideText: 'Nascondi testo',
    onWatch: 'Sull\u2019orologio', phoneOnly: 'Solo sul telefono',
    hint: 'Eliminate dall\u2019orologio, conservate qui. Tocca Rimuovi, poi Salva, per cancellarle definitivamente.',
    emptyWatch: 'Nessuna nota sincronizzata. Apri l\u2019app sull\u2019orologio con il telefono connesso.',
    nothing: 'Niente qui.', copy: 'Copia', copied: 'Copiato \u2713',
    copyFail: 'Copia non riuscita, seleziona sotto', remove: 'Rimuovi', undo: 'Annulla',
    close: 'Chiudi', save: 'Salva'
  },
  pt: {
    copyAll: 'Copiar tudo', showText: 'Mostrar como texto', hideText: 'Ocultar texto',
    onWatch: 'No relógio', phoneOnly: 'Só no telefone',
    hint: 'Apagadas do relógio, guardadas aqui. Toque em Remover e depois em Salvar para apagá-las de vez.',
    emptyWatch: 'Nenhuma nota sincronizada ainda. Abra o app no relógio com o telefone conectado.',
    nothing: 'Nada aqui.', copy: 'Copiar', copied: 'Copiado \u2713',
    copyFail: 'Falha ao copiar, selecione abaixo', remove: 'Remover', undo: 'Desfazer',
    close: 'Fechar', save: 'Salvar'
  }
};

function pickLanguage() {
  var lang = '';
  try {
    var info = Pebble.getActiveWatchInfo && Pebble.getActiveWatchInfo();
    if (info && info.language) lang = info.language;      // e.g. "fr_FR"
  } catch (e) {}
  if (!lang && typeof navigator !== 'undefined') lang = navigator.language || '';
  lang = String(lang).slice(0, 2).toLowerCase();
  return STRINGS[lang] ? lang : 'en';
}

// ---------------------------------------------------------------------------
// Settings page
// ---------------------------------------------------------------------------
function buildPage() {
  var store = loadStore();
  var notes = Object.keys(store).map(function (k) { return store[k]; });
  notes.sort(function (a, b) { return b.time - a.time; });

  var lang = pickLanguage();
  var esc = function (v) {
    return JSON.stringify(v).replace(/</g, '\\u003c').replace(/\u2028/g, '\\u2028').replace(/\u2029/g, '\\u2029');
  };
  var json = JSON.stringify(notes)
    .replace(/</g, '\\u003c')
    .replace(/\u2028/g, '\\u2028')
    .replace(/\u2029/g, '\\u2029');

  var html = [
    '<!DOCTYPE html><html lang="' + lang + '"><head><meta charset="utf-8">',
    '<meta name="viewport" content="width=device-width, initial-scale=1">',
    '<title>Notes+</title><style>',
    ':root{--bg:#f4f4f2;--card:#fff;--fg:#1b1b1b;--muted:#6b6b6b;--accent:#e85d2a;--line:#e2e2de}',
    '@media (prefers-color-scheme:dark){:root{--bg:#121212;--card:#1e1e1e;--fg:#eee;--muted:#9a9a9a;--line:#333}}',
    '*{box-sizing:border-box}',
    'body{margin:0;padding:16px 14px 90px;background:var(--bg);color:var(--fg);font:16px/1.45 -apple-system,Roboto,"Segoe UI",sans-serif}',
    'h1{font-size:22px;margin:4px 0 12px}',
    'h2{font-size:13px;text-transform:uppercase;letter-spacing:.06em;color:var(--muted);margin:22px 0 4px}',
    '.hint{color:var(--muted);font-size:13px;margin:0 0 8px}',
    '.bar{display:flex;gap:8px;flex-wrap:wrap}',
    'button{font:inherit;font-size:14px;border:1px solid var(--line);background:var(--card);color:var(--fg);border-radius:8px;padding:8px 12px}',
    'button.primary{background:var(--accent);border-color:var(--accent);color:#fff}',
    '.card{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:10px 12px;margin:8px 0}',
    '.card.removed{opacity:.4}',
    '.when{font-size:12px;color:var(--muted);display:flex;justify-content:space-between;align-items:center;gap:8px}',
    '.when button{padding:4px 10px;font-size:13px}',
    '.text{white-space:pre-wrap;word-wrap:break-word;margin-top:4px;user-select:text;-webkit-user-select:text}',
    'textarea{width:100%;min-height:220px;margin-top:8px;font:13px/1.4 ui-monospace,Menlo,monospace;background:var(--card);color:var(--fg);border:1px solid var(--line);border-radius:8px;padding:8px}',
    '.foot{position:fixed;left:0;right:0;bottom:0;padding:12px 14px;background:var(--bg);border-top:1px solid var(--line);display:flex;gap:8px}',
    '.foot button{flex:1;padding:12px}',
    '.empty{color:var(--muted);font-style:italic}',
    '</style></head><body>',
    '<h1>Notes+</h1>',
    '<div class="bar"><button class="primary" id="copyAll"></button><button id="toggleText"></button></div>',
    '<textarea id="all" readonly style="display:none"></textarea>',
    '<h2 id="watchHead"></h2><div id="watch"></div>',
    '<h2 id="archHead"></h2>',
    '<p class="hint" id="hint"></p>',
    '<div id="arch"></div>',
    '<div class="foot"><button id="close"></button><button class="primary" id="save"></button></div>',
    '<script>',
    'var NOTES=' + json + ';',
    'var T=' + esc(STRINGS[lang]) + ', LANG=' + esc(lang) + ';',
    'function setText(id,t){document.getElementById(id).textContent=t;}',
    'setText("copyAll",T.copyAll);setText("toggleText",T.showText);setText("hint",T.hint);setText("close",T.close);setText("save",T.save);',
    'var removed={};',
    'function fmt(t){var d=new Date(t*1000);return d.toLocaleDateString(LANG,{year:"numeric",month:"short",day:"numeric"})+" "+d.toLocaleTimeString(LANG,{hour:"numeric",minute:"2-digit"});}',
    'function plain(list){return list.map(function(n){return fmt(n.time)+"\\n"+n.text;}).join("\\n\\n---\\n\\n");}',
    'function showAll(){var ta=document.getElementById("all");ta.value=plain(NOTES.filter(function(n){return !removed[n.id];}));ta.style.display="block";document.getElementById("toggleText").textContent=T.hideText;}',
    'function copy(text,btn){var label=btn.textContent;',
    ' function done(ok){btn.textContent=ok?T.copied:T.copyFail;if(!ok)showAll();setTimeout(function(){btn.textContent=label;},1800);}',
    ' function fallback(){var t=document.createElement("textarea");t.value=text;t.setAttribute("readonly","");t.style.position="fixed";t.style.top="0";t.style.opacity="0";document.body.appendChild(t);t.focus();t.select();try{t.setSelectionRange(0,text.length);}catch(e){}var ok=false;try{ok=document.execCommand("copy");}catch(e){}document.body.removeChild(t);done(ok);}',
    ' if(navigator.clipboard&&navigator.clipboard.writeText){navigator.clipboard.writeText(text).then(function(){done(true);},fallback);}else{fallback();}}',
    'function card(n){var c=document.createElement("div");c.className="card";',
    ' var w=document.createElement("div");w.className="when";var s=document.createElement("span");s.textContent=fmt(n.time);w.appendChild(s);',
    ' var btns=document.createElement("span");var cb=document.createElement("button");cb.textContent=T.copy;cb.onclick=function(){copy(n.text,cb);};btns.appendChild(cb);',
    ' if(!n.onWatch){var rb=document.createElement("button");rb.textContent=T.remove;rb.style.marginLeft="6px";rb.onclick=function(){removed[n.id]=!removed[n.id];c.className=removed[n.id]?"card removed":"card";rb.textContent=removed[n.id]?T.undo:T.remove;};btns.appendChild(rb);}',
    ' w.appendChild(btns);c.appendChild(w);var t=document.createElement("div");t.className="text";t.textContent=n.text;c.appendChild(t);return c;}',
    'function render(id,list,empty){var el=document.getElementById(id);if(!list.length){var p=document.createElement("p");p.className="empty";p.textContent=empty;el.appendChild(p);return;}list.forEach(function(n){el.appendChild(card(n));});}',
    'var onW=NOTES.filter(function(n){return n.onWatch;}),arch=NOTES.filter(function(n){return !n.onWatch;});',
    'document.getElementById("watchHead").textContent=T.onWatch+" ("+onW.length+")";',
    'document.getElementById("archHead").textContent=T.phoneOnly+" ("+arch.length+")";',
    'render("watch",onW,T.emptyWatch);',
    'render("arch",arch,T.nothing);',
    'document.getElementById("copyAll").onclick=function(){copy(plain(NOTES.filter(function(n){return !removed[n.id];})),this);};',
    'document.getElementById("toggleText").onclick=function(){var ta=document.getElementById("all");if(ta.style.display==="none"){showAll();}else{ta.style.display="none";this.textContent=T.showText;}};',
    'function closeWith(obj){location.href="pebblejs://close#"+encodeURIComponent(JSON.stringify(obj));}',
    'document.getElementById("close").onclick=function(){closeWith({});};',
    'document.getElementById("save").onclick=function(){closeWith({remove:Object.keys(removed).filter(function(k){return removed[k];})});};',
    '</script></body></html>'
  ].join('');

  // The trailing "<!--.html" is a long-standing trick so older iOS webviews treat it as HTML.
  return 'data:text/html;charset=utf-8,' + encodeURIComponent(html) + '<!--.html';
}

Pebble.addEventListener('showConfiguration', function () {
  Pebble.openURL(buildPage());
});

Pebble.addEventListener('webviewclosed', function (e) {
  if (!e || !e.response) return;
  var data = null;
  try { data = JSON.parse(decodeURIComponent(e.response)); } catch (err) {
    try { data = JSON.parse(e.response); } catch (err2) { return; }
  }
  if (!data || !data.remove || !data.remove.length) return;
  var store = loadStore();
  data.remove.forEach(function (id) {
    if (store[id] && !store[id].onWatch) delete store[id];   // only archived notes
  });
  saveStore(store);
});
