// BeerTap Control - vanilla JS wiring for the real device API.
// Reimplements the "BeeTap Control.dc.html" Claude Design mockup
// (project e4750120-6cf9-463d-8540-04c588b6e35e) against the actual
// firmware endpoints (src/setup.cpp) instead of its fake demo state. The scale
// board and the Bluetooth display serve this same page.

const GAUGE_RADIUS = 86;
const GAUGE_CIRCUMFERENCE = 2 * Math.PI * GAUGE_RADIUS;
const WEIGHT_POLL_MS = 2000;
const TABS = ['home', 'calibration', 'settings'];

let toastTimer = null;

// The language chosen in the menu, or else the first one the browser prefers
const LANGUAGES = ['en', 'fr', 'es', 'de'];
const language = [localStorage.getItem('language'), ...navigator.languages.map((l) => l.slice(0, 2))]
  .find((l) => LANGUAGES.includes(l)) || 'en';

function t(text) {
  const translated = TRANSLATIONS[text];
  return language !== 'en' && translated ? translated[LANGUAGES.indexOf(language) - 1] : text;
}

// Runs once, before anything else changes the page: it recognises elements by
// their English text.
function translatePage() {
  document.documentElement.lang = language;
  for (const el of document.querySelectorAll('body *')) {
    const text = el.innerHTML.trim().replace(/\s+/g, ' ').replace(/&amp;/g, '&');
    if (t(text) !== text) el.innerHTML = t(text);
    if (el.placeholder) el.placeholder = t(el.placeholder);
    if (el.ariaLabel) el.ariaLabel = t(el.ariaLabel);
  }
}

function setLanguage(value) {
  localStorage.setItem('language', value);
  location.hash = TABS.find((name) => !document.getElementById(`panel-${name}`).hidden);
  location.reload();
}

function showToast(msg) {
  const el = document.getElementById('toast');
  el.textContent = t(msg);
  el.hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => { el.hidden = true; }, 2400);
}

function setTab(tab) {
  for (const name of TABS) {
    document.getElementById(`tab-${name}`).dataset.on = String(tab === name);
    document.getElementById(`panel-${name}`).hidden = tab !== name;
  }
}

function levelColor(level) {
  if (level >= 0.66) return 'var(--level-full)';
  if (level >= 0.50) return 'var(--level-high)';
  if (level >= 0.33) return 'var(--level-mid)';
  if (level >= 0.15) return 'var(--level-low)';
  return 'var(--level-empty)';
}

function updateGauge(weightKg, percent, connected) {
  const level = connected ? percent / 100 : 0;
  const arc = document.getElementById('gauge-arc');
  arc.style.stroke = levelColor(level);
  arc.setAttribute('stroke-dashoffset', String(GAUGE_CIRCUMFERENCE * (1 - level)));
  const weight = weightKg.toLocaleString(language, { minimumFractionDigits: 2, maximumFractionDigits: 2, useGrouping: false });
  for (const id of ['weight-value', 'cal-weight']) {
    document.getElementById(id).textContent = connected ? weight : '--.--';
  }
}

function updateStatusBadges(connected, stale) {
  let tone = 'full', label = 'Live';
  if (!connected) { tone = 'empty'; label = 'Offline'; }
  else if (stale) { tone = 'low'; label = 'Stale'; }

  for (const el of document.querySelectorAll('.js-status-badge')) {
    el.dataset.tone = tone;
    el.querySelector('.label').textContent = t(label);
  }
}

function selectedMode() {
  return document.querySelector('input[name="mode"]:checked').value;
}

function updateSwitchButton() {
  document.getElementById('switch-mode-btn').disabled = selectedMode() === document.body.dataset.mode;
}

function showMode(mode) {
  if (mode === document.body.dataset.mode) return; // keep what the user is selecting
  document.body.dataset.mode = mode;
  document.querySelector(`input[name="mode"][value="${mode}"]`).checked = true;
  updateSwitchButton();
}

async function pollScale() {
  try {
    const [weightRes, statusRes] = await Promise.all([fetch('/weight'), fetch('/scale_status')]);
    const weightKg = parseFloat(await weightRes.text()) || 0;
    const status = await statusRes.json();
    showMode(status.mode);
    document.getElementById('paired-mac').textContent = status.pairedMac || t('Not paired yet');
    updateStatusBadges(status.connected, status.stale);
    updateGauge(weightKg, status.percent, status.connected);
  } catch (e) {
    updateStatusBadges(false, false);
  }
}

async function loadBeerProfile() {
  try {
    const res = await fetch('/beer_profile');
    const profile = await res.json();
    document.getElementById('beer-name').value = profile.name ?? '';
    document.getElementById('beer-sg').value = profile.sg ?? '';
    document.getElementById('beer-ibu').value = profile.ibu ?? '';
    document.getElementById('beer-ebc').value = profile.ebc ?? '';
    document.getElementById('beer-abv').value = profile.abv ?? '';
    document.getElementById('capacity').value = profile.capacity ?? 19;
    document.getElementById('save-profile-btn').disabled = false;
  } catch (e) {
    // Save stays disabled: it would overwrite the profile with blank fields
    showToast('Could not load the beer settings - reload the page');
  }
}

async function postForm(path, params) {
  const res = await fetch(path, { method: 'POST', body: new URLSearchParams(params) });
  if (!res.ok) throw new Error(await res.text());
}

async function saveBeerProfile() {
  const name = document.getElementById('beer-name').value;
  const sg = document.getElementById('beer-sg').value;
  const ibu = document.getElementById('beer-ibu').value;
  const ebc = document.getElementById('beer-ebc').value;
  const abv = document.getElementById('beer-abv').value;
  try {
    await Promise.all([
      postForm('/beer_name', { beer_name: name }),
      postForm('/beer_sg', { beer_sg: sg }),
      postForm('/beer_ibu', { beer_ibu: ibu }),
      postForm('/beer_ebc', { beer_ebc: ebc }),
      postForm('/beer_abv', { beer_abv: abv }),
    ]);
    showToast('Beer profile saved');
  } catch (e) {
    showToast(e.message || 'Failed to save beer profile');
  }
}

async function saveCapacity() {
  const capacity = document.getElementById('capacity').value;
  try {
    await postForm('/beer_capacity', { beer_capacity: capacity });
  } catch (e) {
    showToast('Failed to save capacity');
  }
}

async function doTare() {
  try {
    await postForm('/tare', {});
    showToast('Zeroing the scale...');
  } catch (e) {
    showToast(e.message || 'Tare command failed');
  }
}

async function doCalibrate() {
  try {
    await postForm('/calibrate', { known_weight: document.getElementById('known-weight').value });
    showToast('Scale calibrated');
    pollScale();
  } catch (e) {
    showToast(e.message || 'Calibration failed');
  }
}

async function doRestart() {
  showToast('Restarting BeerTap display...');
  try { await fetch('/restart', { method: 'POST' }); } catch (e) { /* expected: device restarts mid-response */ }
}

async function doSwitchMode() {
  try {
    await postForm('/switch_mode', {});
    showToast('The scale is restarting...');
  } catch (e) {
    showToast(e.message || 'Could not reach the scale');
  }
}

async function doResetPairing() {
  try {
    await postForm('/reset_pairing', {});
    showToast('Pairing reset - the next scale found will be used');
  } catch (e) {
    showToast('Could not reset the pairing');
  }
}

async function doResetWifi() {
  showToast('Wifi settings cleared - device will boot into AP setup mode');
  try { await fetch('/reset_wifi', { method: 'POST' }); } catch (e) { /* expected: device restarts mid-response */ }
}

async function loadMqttConfig() {
  try {
    const res = await fetch('/mqtt_config');
    const cfg = await res.json();
    document.getElementById('mqtt-host').value = cfg.host ?? '';
    document.getElementById('mqtt-port').value = cfg.port ?? 1883;
    document.getElementById('mqtt-user').value = cfg.user ?? '';
  } catch (e) {
    console.warn('Could not load MQTT config', e);
  }
}

async function saveMqttConfig() {
  try {
    await postForm('/mqtt_config', {
      mqtt_host: document.getElementById('mqtt-host').value,
      mqtt_port: document.getElementById('mqtt-port').value,
      mqtt_user: document.getElementById('mqtt-user').value,
      mqtt_password: document.getElementById('mqtt-password').value,
    });
    document.getElementById('mqtt-password').value = '';
    showToast('MQTT settings saved');
  } catch (e) {
    showToast('Failed to save MQTT settings');
  }
}

function uploadOta(file, mode, onProgress) {
  return fetch(`/ota/start?mode=${mode}`)
    .then((startRes) => {
      if (!startRes.ok) return startRes.text().then((t) => { throw new Error(t || 'Failed to start update'); });
      return new Promise((resolve, reject) => {
        const xhr = new XMLHttpRequest();
        xhr.open('POST', '/ota/upload');
        xhr.upload.onprogress = (e) => { if (e.lengthComputable) onProgress(e.loaded / e.total); };
        xhr.onload = () => (xhr.status === 200 ? resolve() : reject(new Error(xhr.responseText || 'Upload failed')));
        xhr.onerror = () => reject(new Error('Network error during upload'));
        const formData = new FormData();
        formData.append('file', file, file.name);
        xhr.send(formData);
      });
    });
}

function setupUploadCard(prefix, mode, successMsg) {
  const fileInput = document.getElementById(`${prefix}-file`);
  const nameEl = document.getElementById(`${prefix}-file-name`);
  const button = document.getElementById(`${prefix}-upload-btn`);
  const progressWrap = document.getElementById(`${prefix}-progress-wrap`);
  const progressFill = document.getElementById(`${prefix}-progress-fill`);
  const progressPct = document.getElementById(`${prefix}-progress-pct`);
  let selectedFile = null;

  fileInput.addEventListener('change', () => {
    selectedFile = fileInput.files && fileInput.files[0] ? fileInput.files[0] : null;
    nameEl.textContent = selectedFile ? selectedFile.name : t('Choose a .bin file...');
    nameEl.style.color = selectedFile ? 'var(--text-primary)' : 'var(--text-muted)';
  });

  button.addEventListener('click', async () => {
    if (!selectedFile) { showToast('Choose a file first'); return; }
    button.disabled = true;
    progressWrap.hidden = false;
    progressFill.style.width = '0%';
    progressPct.textContent = '0%';
    button.textContent = t('Uploading...');
    try {
      await uploadOta(selectedFile, mode, (frac) => {
        const pct = Math.round(frac * 100);
        progressFill.style.width = `${pct}%`;
        progressPct.textContent = `${pct}%`;
      });
      showToast(successMsg);
      fileInput.value = '';
      selectedFile = null;
      nameEl.textContent = t('Choose a .bin file...');
      nameEl.style.color = 'var(--text-muted)';
    } catch (e) {
      showToast(e.message || 'Upload failed');
    } finally {
      button.disabled = false;
      progressWrap.hidden = true;
      button.textContent = t(prefix === 'ota' ? 'Upload & install' : 'Upload filesystem');
    }
  });
}

function init() {
  translatePage();
  document.getElementById('language').value = language;
  document.getElementById('language').addEventListener('change', (e) => setLanguage(e.target.value));

  for (const name of TABS) {
    document.getElementById(`tab-${name}`).addEventListener('click', () => setTab(name));
  }

  document.getElementById('tare-btn').addEventListener('click', doTare);
  document.getElementById('cal-zero-btn').addEventListener('click', doTare);
  document.getElementById('calibrate-btn').addEventListener('click', doCalibrate);
  document.getElementById('capacity').addEventListener('change', saveCapacity);
  document.getElementById('save-profile-btn').addEventListener('click', saveBeerProfile);
  document.getElementById('restart-btn').addEventListener('click', doRestart);
  document.getElementById('reset-wifi-btn').addEventListener('click', doResetWifi);
  document.getElementById('switch-mode-btn').addEventListener('click', doSwitchMode);
  document.getElementById('reset-pairing-btn').addEventListener('click', doResetPairing);
  for (const radio of document.querySelectorAll('input[name="mode"]')) {
    radio.addEventListener('change', updateSwitchButton);
  }
  document.getElementById('mqtt-save-btn').addEventListener('click', saveMqttConfig);

  setupUploadCard('ota', 'firmware', 'Firmware installed - rebooting BeerTap display');
  setupUploadCard('spiffs', 'fs', 'Filesystem image installed - reloading web UI');

  const tab = location.hash.slice(1);
  setTab(TABS.includes(tab) ? tab : 'home');

  loadBeerProfile();
  loadMqttConfig();
  pollScale();
  setInterval(pollScale, WEIGHT_POLL_MS);
}

// ---------------------------------------------------------------------------
// Translations: English text -> [French, Spanish, German]. The keys are the
// exact English texts of index.html, of this file and of the messages sent by
// the firmware. A text that is missing here stays in English.
// ---------------------------------------------------------------------------
const TRANSLATIONS = {
  // Tabs and status
  'Language': ['Langue', 'Idioma', 'Sprache'],
  'Home': ['Accueil', 'Inicio', 'Start'],
  'Calibration': ['Étalonnage', 'Calibración', 'Kalibrierung'],
  'Settings': ['Réglages', 'Ajustes', 'Einstellungen'],
  'Live': ['En direct', 'En vivo', 'Live'],
  'Stale': ['Ancien', 'Sin datos nuevos', 'Veraltet'],
  'Offline': ['Hors ligne', 'Sin conexión', 'Offline'],
  'Connected': ['Connecté', 'Conectado', 'Verbunden'],

  // Home
  'Live scale reading': ['Poids en direct', 'Peso en vivo', 'Aktuelles Gewicht'],
  'Tare': ['Tare', 'Tara', 'Tara'],
  'Place the <strong>empty keg</strong> on the scale, then tare it - the round display uses this as its zero point.': [
    'Posez le <strong>fût vide</strong> sur la balance, puis faites la tare : l\'écran rond s\'en sert comme zéro.',
    'Coloque el <strong>barril vacío</strong> en la báscula y haga la tara: la pantalla redonda lo usa como cero.',
    'Stellen Sie das <strong>leere Fass</strong> auf die Waage und tarieren Sie: Das runde Display nutzt das als Nullpunkt.'],
  'Tare scale': ['Faire la tare', 'Hacer la tara', 'Tarieren'],
  'Full keg': ['Fût plein', 'Barril lleno', 'Volles Fass'],
  'The ring matches the round display: weight divided by the beer\'s gravity gives litres, compared with the full keg above.': [
    'L\'anneau suit l\'écran rond : le poids divisé par la densité de la bière donne les litres, comparés au fût plein ci-dessus.',
    'El anillo coincide con la pantalla redonda: el peso dividido por la densidad de la cerveza da los litros, comparados con el barril lleno de arriba.',
    'Der Ring entspricht dem runden Display: Gewicht geteilt durch die Dichte des Biers ergibt Liter, verglichen mit dem vollen Fass oben.'],
  'Beer settings': ['Réglages de la bière', 'Datos de la cerveza', 'Bierdaten'],
  'Beer name': ['Nom de la bière', 'Nombre de la cerveza', 'Name des Biers'],
  'Untitled beer': ['Bière sans nom', 'Cerveza sin nombre', 'Bier ohne Namen'],
  'Specific gravity (SG)': ['Densité (SG)', 'Densidad (SG)', 'Dichte (SG)'],
  'ABV': ['Alcool (ABV)', 'Alcohol (ABV)', 'Alkohol (ABV)'],
  'EBC (color)': ['EBC (couleur)', 'EBC (color)', 'EBC (Farbe)'],
  'Save': ['Enregistrer', 'Guardar', 'Speichern'],

  // Calibration
  'Calibrate the scale': ['Étalonner la balance', 'Calibrar la báscula', 'Waage kalibrieren'],
  'Do this once for a new scale. You need something you know the weight of, ideally 5 kg or more.': [
    'À faire une fois pour une nouvelle balance. Il vous faut un objet dont vous connaissez le poids, idéalement 5 kg ou plus.',
    'Hágalo una vez con una báscula nueva. Necesita algo cuyo peso conozca, idealmente 5 kg o más.',
    'Bei einer neuen Waage einmal nötig. Sie brauchen etwas mit bekanntem Gewicht, am besten 5 kg oder mehr.'],
  'Live reading': ['Poids en direct', 'Peso en vivo', 'Aktuelles Gewicht'],
  'Scale': ['Balance', 'Báscula', 'Waage'],
  '1. Put the empty keg on the scale and zero it. Wait until the reading is 0.': [
    '1. Posez le fût vide sur la balance et remettez-la à zéro. Attendez que le poids affiche 0.',
    '1. Coloque el barril vacío en la báscula y póngala a cero. Espere a que el peso marque 0.',
    '1. Stellen Sie das leere Fass auf die Waage und setzen Sie sie auf null. Warten Sie, bis das Gewicht 0 anzeigt.'],
  'Zero scale': ['Mettre à zéro', 'Poner a cero', 'Auf null setzen'],
  '2. Add the known weight. Wait until the reading is steady, then enter the real weight.': [
    '2. Ajoutez le poids connu. Attendez que l\'affichage soit stable, puis saisissez le poids réel.',
    '2. Añada el peso conocido. Espere a que la lectura sea estable e introduzca el peso real.',
    '2. Legen Sie das bekannte Gewicht dazu. Warten Sie, bis die Anzeige stabil ist, und geben Sie das echte Gewicht ein.'],
  'Known weight': ['Poids connu', 'Peso conocido', 'Bekanntes Gewicht'],
  'e.g. 5': ['ex. 5', 'p. ej. 5', 'z. B. 5'],
  'Calibrate': ['Étalonner', 'Calibrar', 'Kalibrieren'],

  // Settings: display connection and pairing
  'Display connection': ['Connexion de l\'écran', 'Conexión de la pantalla', 'Display-Verbindung'],
  'The scale sends the weight to': ['La balance envoie le poids à', 'La báscula envía el peso a', 'Die Waage sendet das Gewicht an'],
  'The wired display': ['L\'écran filaire', 'La pantalla con cable', 'Das verkabelte Display'],
  'A Bluetooth display': ['Un écran Bluetooth', 'Una pantalla Bluetooth', 'Ein Bluetooth-Display'],
  'Switching to Bluetooth restarts the scale without Wifi, so this page goes away. The Bluetooth display has its own page, with its own beer settings. To come back, use this setting on that page, or hold <strong>BOOT</strong> on the scale for 10 seconds.': [
    'Passer en Bluetooth redémarre la balance sans Wifi : cette page disparaît. L\'écran Bluetooth a sa propre page, avec ses propres réglages de bière. Pour revenir, utilisez ce réglage sur cette autre page, ou maintenez <strong>BOOT</strong> sur la balance pendant 10 secondes.',
    'Al cambiar a Bluetooth, la báscula se reinicia sin Wifi y esta página desaparece. La pantalla Bluetooth tiene su propia página, con sus propios datos de la cerveza. Para volver, use este ajuste en esa página o mantenga pulsado <strong>BOOT</strong> en la báscula durante 10 segundos.',
    'Beim Wechsel zu Bluetooth startet die Waage ohne WLAN neu, und diese Seite verschwindet. Das Bluetooth-Display hat eine eigene Seite mit eigenen Bierdaten. Zurück geht es mit dieser Einstellung auf jener Seite, oder halten Sie <strong>BOOT</strong> an der Waage 10 Sekunden lang gedrückt.'],
  'Switching to the wired display restarts the scale and connects it to Wifi, and this display shows it as offline. The scale then has its own page, with its own beer settings.': [
    'Passer à l\'écran filaire redémarre la balance et la connecte au Wifi ; cet écran l\'affiche alors hors ligne. La balance a ensuite sa propre page, avec ses propres réglages de bière.',
    'Al cambiar a la pantalla con cable, la báscula se reinicia y se conecta al Wifi, y esta pantalla la muestra sin conexión. La báscula tiene entonces su propia página, con sus propios datos de la cerveza.',
    'Beim Wechsel zum verkabelten Display startet die Waage neu und verbindet sich mit dem WLAN; dieses Display zeigt sie dann als offline an. Die Waage hat danach eine eigene Seite mit eigenen Bierdaten.'],
  'Switch and restart the scale': ['Changer et redémarrer la balance', 'Cambiar y reiniciar la báscula', 'Wechseln und Waage neu starten'],
  'Paired scale': ['Balance associée', 'Báscula vinculada', 'Gekoppelte Waage'],
  'Address': ['Adresse', 'Dirección', 'Adresse'],
  'Not paired yet': ['Pas encore associée', 'Aún sin vincular', 'Noch nicht gekoppelt'],
  'The display stays with the first scale it finds, so several pairs can share a room. Reset the pairing to use another scale.': [
    'L\'écran garde la première balance trouvée : plusieurs paires peuvent donc partager une pièce. Réinitialisez l\'association pour utiliser une autre balance.',
    'La pantalla se queda con la primera báscula que encuentra, así que varias parejas pueden compartir una sala. Restablezca la vinculación para usar otra báscula.',
    'Das Display bleibt bei der ersten gefundenen Waage, so können mehrere Paare in einem Raum stehen. Setzen Sie die Kopplung zurück, um eine andere Waage zu nutzen.'],
  'Reset pairing': ['Réinitialiser l\'association', 'Restablecer vinculación', 'Kopplung zurücksetzen'],

  // Settings: Wifi, updates, MQTT, system
  'Wifi': ['Wifi', 'Wifi', 'WLAN'],
  'Hostname': ['Nom d\'hôte', 'Nombre de host', 'Hostname'],
  'Status': ['État', 'Estado', 'Status'],
  'Credentials are set once via the <strong>TapDisplay_AP</strong> captive portal on first boot. If the saved network changes, reset Wifi below and reconnect to that portal.': [
    'Les identifiants se saisissent une fois, au premier démarrage, sur le réseau <strong>TapDisplay_AP</strong>. Si votre réseau change, réinitialisez le Wifi ci-dessous et reconnectez-vous à <strong>TapDisplay_AP</strong>.',
    'Los datos de acceso se introducen una vez, en el primer arranque, en la red <strong>TapDisplay_AP</strong>. Si su red cambia, restablezca el Wifi abajo y vuelva a conectarse a <strong>TapDisplay_AP</strong>.',
    'Die Zugangsdaten werden einmal beim ersten Start über das Netz <strong>TapDisplay_AP</strong> eingegeben. Wenn sich Ihr Netz ändert, setzen Sie das WLAN unten zurück und verbinden Sie sich erneut mit <strong>TapDisplay_AP</strong>.'],
  'Reset Wifi': ['Réinitialiser le Wifi', 'Restablecer Wifi', 'WLAN zurücksetzen'],
  'Firmware update': ['Mise à jour du firmware', 'Actualización del firmware', 'Firmware-Update'],
  'Running': ['Version', 'Versión', 'Version'],
  'Uploads a compiled <code>.bin</code> straight to the device\'s onboard updater. Keep the display powered until it finishes and reboots.': [
    'Envoie un fichier <code>.bin</code> compilé directement à l\'appareil. Ne coupez pas l\'alimentation avant la fin et le redémarrage.',
    'Envía un archivo <code>.bin</code> compilado directamente al dispositivo. No corte la alimentación hasta que termine y se reinicie.',
    'Lädt eine kompilierte <code>.bin</code>-Datei direkt auf das Gerät. Trennen Sie es nicht vom Strom, bis es fertig ist und neu gestartet hat.'],
  'FILE': ['FICHIER', 'ARCHIVO', 'DATEI'],
  'Choose a .bin file...': ['Choisir un fichier .bin...', 'Elegir un archivo .bin...', '.bin-Datei auswählen...'],
  'Choose a file first': ['Choisissez d\'abord un fichier', 'Elija primero un archivo', 'Wählen Sie zuerst eine Datei'],
  'Uploading firmware': ['Envoi du firmware', 'Enviando el firmware', 'Firmware wird hochgeladen'],
  'Uploading...': ['Envoi...', 'Enviando...', 'Wird hochgeladen...'],
  'Upload & install': ['Envoyer et installer', 'Enviar e instalar', 'Hochladen und installieren'],
  'Filesystem image (SPIFFS)': ['Image des fichiers (SPIFFS)', 'Imagen de archivos (SPIFFS)', 'Dateisystem-Image (SPIFFS)'],
  'Separate from firmware - this is the <code>data/</code> image (this web UI, beer icons). Required after any change to those files.': [
    'Séparée du firmware : c\'est l\'image de <code>data/</code> (cette page web, les images de bière). Nécessaire après toute modification de ces fichiers.',
    'Independiente del firmware: es la imagen de <code>data/</code> (esta página web, los iconos de cerveza). Necesaria tras cualquier cambio en esos archivos.',
    'Getrennt von der Firmware: das Image von <code>data/</code> (diese Webseite, die Biersymbole). Nach jeder Änderung an diesen Dateien nötig.'],
  'Uploading filesystem': ['Envoi des fichiers', 'Enviando los archivos', 'Dateisystem wird hochgeladen'],
  'Upload filesystem': ['Envoyer les fichiers', 'Enviar los archivos', 'Dateisystem hochladen'],
  'Publishes keg weight, scale status and the beer profile to a broker, with Home Assistant auto-discovery. Leave the host blank to disable.': [
    'Publie le poids du fût, l\'état de la balance et les réglages de la bière sur un broker, avec détection automatique par Home Assistant. Laissez l\'hôte vide pour désactiver.',
    'Publica el peso del barril, el estado de la báscula y los datos de la cerveza en un broker, con detección automática en Home Assistant. Deje el host vacío para desactivarlo.',
    'Veröffentlicht Fassgewicht, Waagenstatus und Bierdaten an einen Broker, mit automatischer Erkennung durch Home Assistant. Lassen Sie den Host leer, um das abzuschalten.'],
  'Broker host': ['Hôte du broker', 'Host del broker', 'Broker-Host'],
  'e.g. homeassistant.local': ['ex. homeassistant.local', 'p. ej. homeassistant.local', 'z. B. homeassistant.local'],
  'Port': ['Port', 'Puerto', 'Port'],
  'Username': ['Nom d\'utilisateur', 'Usuario', 'Benutzername'],
  'optional': ['facultatif', 'opcional', 'optional'],
  'Password': ['Mot de passe', 'Contraseña', 'Passwort'],
  'leave blank to keep current': ['laisser vide pour garder l\'actuel', 'vacío para mantener la actual', 'leer lassen, um es zu behalten'],
  'System': ['Système', 'Sistema', 'System'],
  'Board': ['Carte', 'Placa', 'Platine'],
  'Firmware': ['Firmware', 'Firmware', 'Firmware'],
  'Danger zone': ['Zone sensible', 'Zona de riesgo', 'Gefahrenbereich'],
  'Restart the board to apply changes': ['Redémarrer la carte pour appliquer les changements', 'Reiniciar la placa para aplicar los cambios', 'Platine neu starten, um Änderungen zu übernehmen'],
  'Restart': ['Redémarrer', 'Reiniciar', 'Neu starten'],

  // Messages from this page
  'Could not load the beer settings - reload the page': ['Impossible de charger les réglages de la bière, rechargez la page', 'No se pudieron cargar los datos de la cerveza, recargue la página', 'Bierdaten konnten nicht geladen werden, bitte Seite neu laden'],
  'Beer profile saved': ['Réglages de la bière enregistrés', 'Datos de la cerveza guardados', 'Bierdaten gespeichert'],
  'Failed to save beer profile': ['Échec de l\'enregistrement de la bière', 'No se pudieron guardar los datos de la cerveza', 'Bierdaten konnten nicht gespeichert werden'],
  'Failed to save capacity': ['Échec de l\'enregistrement de la capacité', 'No se pudo guardar la capacidad', 'Fassgröße konnte nicht gespeichert werden'],
  'Zeroing the scale...': ['Mise à zéro de la balance...', 'Poniendo la báscula a cero...', 'Waage wird auf null gesetzt...'],
  'Tare command failed': ['Échec de la tare', 'Falló la tara', 'Tarieren fehlgeschlagen'],
  'Scale calibrated': ['Balance étalonnée', 'Báscula calibrada', 'Waage kalibriert'],
  'Calibration failed': ['Échec de l\'étalonnage', 'Falló la calibración', 'Kalibrierung fehlgeschlagen'],
  'Restarting BeerTap display...': ['Redémarrage de l\'écran BeerTap...', 'Reiniciando la pantalla BeerTap...', 'BeerTap-Display startet neu...'],
  'The scale is restarting...': ['La balance redémarre...', 'La báscula se está reiniciando...', 'Die Waage startet neu...'],
  'Could not reach the scale': ['Balance injoignable', 'No se pudo contactar con la báscula', 'Waage nicht erreichbar'],
  'Pairing reset - the next scale found will be used': ['Association réinitialisée : la prochaine balance trouvée sera utilisée', 'Vinculación restablecida: se usará la próxima báscula encontrada', 'Kopplung zurückgesetzt: Die nächste gefundene Waage wird verwendet'],
  'Could not reset the pairing': ['Impossible de réinitialiser l\'association', 'No se pudo restablecer la vinculación', 'Kopplung konnte nicht zurückgesetzt werden'],
  'Wifi settings cleared - device will boot into AP setup mode': ['Wifi réinitialisé : reconnectez-vous au réseau TapDisplay_AP', 'Wifi restablecido: conéctese a la red TapDisplay_AP', 'WLAN zurückgesetzt: Verbinden Sie sich mit dem Netz TapDisplay_AP'],
  'MQTT settings saved': ['Réglages MQTT enregistrés', 'Ajustes MQTT guardados', 'MQTT-Einstellungen gespeichert'],
  'Failed to save MQTT settings': ['Échec de l\'enregistrement MQTT', 'No se pudieron guardar los ajustes MQTT', 'MQTT-Einstellungen konnten nicht gespeichert werden'],
  'Failed to start update': ['Impossible de démarrer la mise à jour', 'No se pudo iniciar la actualización', 'Update konnte nicht gestartet werden'],
  'Upload failed': ['Échec de l\'envoi', 'Falló el envío', 'Hochladen fehlgeschlagen'],
  'Network error during upload': ['Erreur réseau pendant l\'envoi', 'Error de red durante el envío', 'Netzwerkfehler beim Hochladen'],
  'Firmware installed - rebooting BeerTap display': ['Firmware installé, l\'écran BeerTap redémarre', 'Firmware instalado, la pantalla BeerTap se reinicia', 'Firmware installiert, BeerTap-Display startet neu'],
  'Filesystem image installed - reloading web UI': ['Fichiers installés, la page web redémarre', 'Archivos instalados, la página web se reinicia', 'Dateisystem installiert, Webseite startet neu'],

  // Messages from the firmware
  'The scale is not answering': ['La balance ne répond pas', 'La báscula no responde', 'Die Waage antwortet nicht'],
  'The scale did not answer': ['La balance n\'a pas répondu', 'La báscula no respondió', 'Die Waage hat nicht geantwortet'],
  'The scale is not connected': ['La balance n\'est pas connectée', 'La báscula no está conectada', 'Die Waage ist nicht verbunden'],
  'The scale does not know this command, update its firmware': ['La balance ne connaît pas cette commande, mettez son firmware à jour', 'La báscula no conoce este comando, actualice su firmware', 'Die Waage kennt diesen Befehl nicht, bitte Firmware aktualisieren'],
  'Still zeroing, try again in a few seconds': ['Mise à zéro en cours, réessayez dans quelques secondes', 'Aún se está poniendo a cero, inténtelo en unos segundos', 'Wird noch auf null gesetzt, bitte gleich noch einmal versuchen'],
  'Enter the weight in kg': ['Saisissez le poids en kg', 'Introduzca el peso en kg', 'Geben Sie das Gewicht in kg ein'],
  'No added weight detected. Zero the scale, then add the weight': ['Aucun poids ajouté détecté. Mettez la balance à zéro, puis ajoutez le poids', 'No se detectó peso añadido. Ponga la báscula a cero y añada el peso', 'Kein zusätzliches Gewicht erkannt. Waage auf null setzen, dann Gewicht auflegen'],
  'Specific gravity must be above 0': ['La densité doit être supérieure à 0', 'La densidad debe ser mayor que 0', 'Die Dichte muss über 0 liegen'],
};

document.addEventListener('DOMContentLoaded', init);
