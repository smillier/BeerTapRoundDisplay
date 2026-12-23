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

function showToast(msg) {
  const el = document.getElementById('toast');
  el.textContent = msg;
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
  for (const id of ['weight-value', 'cal-weight']) {
    document.getElementById(id).textContent = connected ? weightKg.toFixed(2) : '--.--';
  }
}

function updateStatusBadges(connected, stale) {
  let tone = 'full', label = 'Live';
  if (!connected) { tone = 'empty'; label = 'Offline'; }
  else if (stale) { tone = 'low'; label = 'Stale'; }

  for (const el of document.querySelectorAll('.js-status-badge')) {
    el.dataset.tone = tone;
    el.querySelector('.label').textContent = label;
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
    document.getElementById('paired-mac').textContent = status.pairedMac || 'Not paired yet';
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
    nameEl.textContent = selectedFile ? selectedFile.name : 'Choose a .bin file...';
    nameEl.style.color = selectedFile ? 'var(--text-primary)' : 'var(--text-muted)';
  });

  button.addEventListener('click', async () => {
    if (!selectedFile) { showToast('Choose a file first'); return; }
    button.disabled = true;
    progressWrap.hidden = false;
    progressFill.style.width = '0%';
    progressPct.textContent = '0%';
    button.textContent = 'Uploading...';
    try {
      await uploadOta(selectedFile, mode, (frac) => {
        const pct = Math.round(frac * 100);
        progressFill.style.width = `${pct}%`;
        progressPct.textContent = `${pct}%`;
      });
      showToast(successMsg);
      fileInput.value = '';
      selectedFile = null;
      nameEl.textContent = 'Choose a .bin file...';
      nameEl.style.color = 'var(--text-muted)';
    } catch (e) {
      showToast(e.message || 'Upload failed');
    } finally {
      button.disabled = false;
      progressWrap.hidden = true;
      button.textContent = prefix === 'ota' ? 'Upload & install' : 'Upload filesystem';
    }
  });
}

function init() {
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

document.addEventListener('DOMContentLoaded', init);
