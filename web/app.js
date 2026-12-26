const REFRESH_MS = 2000;
const ZONE_LIMIT_MIN = 0.5;
const ZONE_LIMIT_MAX = 7;
const ZONE_MIN_GAP = 0.2;

const stateLabels = {
  empty: "Empty",
  approaching: "Approaching",
  parked: "Parked",
  too_close: "Too Close",
  error: "Sensor Error",
};

const stateDescriptions = {
  empty: "No vehicle detected within range.",
  approaching: "Vehicle detected. Guide into the bay.",
  parked: "Vehicle is in the target parking zone.",
  too_close: "Vehicle is too close. Back up slightly.",
  error: "Sensor reading unavailable.",
};

const spotsGrid = document.getElementById("spots-grid");
const connectionStatus = document.getElementById("connection-status");
const lastUpdated = document.getElementById("last-updated");
const occupiedCount = document.getElementById("occupied-count");
const availableCount = document.getElementById("available-count");
const detectRange = document.getElementById("detect-range");
const updateForms = Array.from(document.querySelectorAll(".update-form"));
const updateStatus = document.getElementById("update-status");
const updateProgress = document.querySelector(".update-progress");
const updateProgressBar = document.getElementById("update-progress-bar");
const parkMinSlider = document.getElementById("park-min");
const parkMaxSlider = document.getElementById("park-max");
const parkMinOut = document.getElementById("park-min-out");
const parkMaxOut = document.getElementById("park-max-out");
const zoneFill = document.getElementById("zone-fill");
const zoneBandClose = document.getElementById("zone-band-close");
const zoneBandClear = document.getElementById("zone-band-clear");
const zoneMarker = document.getElementById("zone-marker");
const zoneSaveStatus = document.getElementById("zone-save-status");
const insightTooClose = document.getElementById("insight-too-close");
const insightParkZone = document.getElementById("insight-park-zone");
const insightClear = document.getElementById("insight-clear");
const colorTooCloseInput = document.getElementById("color-too-close");
const colorParkInput = document.getElementById("color-park");
const colorClearInput = document.getElementById("color-clear");
const insightCards = Array.from(document.querySelectorAll(".insight-card"));
const otaDialog = document.getElementById("ota-dialog");
const otaOpenButton = document.getElementById("ota-open");
const otaCloseButton = document.getElementById("ota-close");
let refreshTimer;
let liveDistanceFt = null;
let zoneDirty = false;
let colorDirty = false;
let otaBusy = false;

const DEFAULT_COLORS = {
  color_too_close: "#d21818",
  color_park: "#d21818",
  color_clear: "#00b446",
};

const carGraphic = `
  <svg class="spot-car" viewBox="0 0 92 52" aria-hidden="true">
    <path fill="currentColor" d="M18 34h56c3 0 5 2 5 5v3H13v-3c0-3 2-5 5-5Z"/>
    <path fill="currentColor" d="M24 18h28l12 12H18l6-12Z"/>
    <circle cx="28" cy="42" r="6" fill="#052e16"/>
    <circle cx="64" cy="42" r="6" fill="#052e16"/>
    <circle cx="28" cy="42" r="2.5" fill="#86efac"/>
    <circle cx="64" cy="42" r="2.5" fill="#86efac"/>
  </svg>
`;

function formatDistance(spot) {
  if (!spot.valid || spot.distance_ft == null) {
    return "--";
  }
  return `${Number(spot.distance_ft).toFixed(1)} ft`;
}

function renderSpots(spots) {
  spotsGrid.innerHTML = spots
    .map((spot) => {
      const state = spot.state || "error";
      const parked = state === "parked";
      return `
        <article class="spot-card" data-state="${state}"${parked ? ' data-occupied="true"' : ""}>
          <div class="spot-top">
            <h2 class="spot-title">${spot.label || `Spot ${spot.id}`}</h2>
            <span class="state-pill" data-state="${state}">${stateLabels[state] || state}</span>
          </div>
          <div class="spot-body">
            <div>
              <div class="distance">${formatDistance(spot)} <small>from sensor</small></div>
              <p class="spot-detail">${stateDescriptions[state] || ""}</p>
            </div>
            ${parked ? carGraphic : ""}
          </div>
        </article>
      `;
    })
    .join("");
}

function normalizeHex(value, fallback) {
  const raw = String(value || "").trim();
  if (/^#[0-9a-fA-F]{6}$/.test(raw)) {
    return raw.toLowerCase();
  }
  return fallback;
}

function applyZoneColors(colors) {
  const tooClose = normalizeHex(colors.color_too_close, DEFAULT_COLORS.color_too_close);
  const park = normalizeHex(colors.color_park, DEFAULT_COLORS.color_park);
  const clear = normalizeHex(colors.color_clear, DEFAULT_COLORS.color_clear);

  document.documentElement.style.setProperty("--zone-too-close", tooClose);
  document.documentElement.style.setProperty("--zone-park", park);
  document.documentElement.style.setProperty("--zone-clear", clear);
  colorTooCloseInput.value = tooClose;
  colorParkInput.value = park;
  colorClearInput.value = clear;
}

function currentZoneColors() {
  return {
    color_too_close: colorTooCloseInput.value,
    color_park: colorParkInput.value,
    color_clear: colorClearInput.value,
  };
}

function ftToPercent(ft) {
  return ((ft - ZONE_LIMIT_MIN) / (ZONE_LIMIT_MAX - ZONE_LIMIT_MIN)) * 100;
}

function clampZoneValues() {
  let minVal = Number(parkMinSlider.value);
  let maxVal = Number(parkMaxSlider.value);

  if (maxVal - minVal < ZONE_MIN_GAP) {
    if (zoneDirty === "min" || document.activeElement === parkMinSlider) {
      minVal = maxVal - ZONE_MIN_GAP;
    } else {
      maxVal = minVal + ZONE_MIN_GAP;
    }
  }

  minVal = Math.min(Math.max(minVal, ZONE_LIMIT_MIN), ZONE_LIMIT_MAX - ZONE_MIN_GAP);
  maxVal = Math.min(Math.max(maxVal, minVal + ZONE_MIN_GAP), ZONE_LIMIT_MAX);

  parkMinSlider.value = minVal.toFixed(1);
  parkMaxSlider.value = maxVal.toFixed(1);
  return { minVal, maxVal };
}

function updateZoneUi() {
  const { minVal, maxVal } = clampZoneValues();
  const minPct = ftToPercent(minVal);
  const maxPct = ftToPercent(maxVal);

  zoneBandClose.style.width = `${minPct}%`;
  zoneFill.style.left = `${minPct}%`;
  zoneFill.style.width = `${maxPct - minPct}%`;
  zoneBandClear.style.width = `${100 - maxPct}%`;

  parkMinOut.textContent = minVal.toFixed(1);
  parkMaxOut.textContent = maxVal.toFixed(1);

  insightTooClose.textContent = `Closer than ${minVal.toFixed(1)} ft`;
  insightParkZone.textContent = `${minVal.toFixed(1)}–${maxVal.toFixed(1)} ft`;
  insightClear.textContent = `Farther than ${maxVal.toFixed(1)} ft`;

  if (liveDistanceFt != null) {
    const markerPct = Math.min(100, Math.max(0, ftToPercent(liveDistanceFt)));
    zoneMarker.hidden = false;
    zoneMarker.style.left = `${markerPct}%`;
  } else {
    zoneMarker.hidden = true;
  }
}

function applyZoneFromStatus(data) {
  if (!colorDirty) {
    applyZoneColors(data);
  }
  if (zoneDirty || document.activeElement === parkMinSlider || document.activeElement === parkMaxSlider) {
    return;
  }
  if (data.park_min_ft != null) {
    parkMinSlider.value = Number(data.park_min_ft).toFixed(1);
  }
  if (data.park_max_ft != null) {
    parkMaxSlider.value = Number(data.park_max_ft).toFixed(1);
  }
  updateZoneUi();
}

async function loadSettings() {
  try {
    const response = await fetch("/api/settings", { cache: "no-store" });
    if (!response.ok) {
      return;
    }
    const data = await response.json();
    applyZoneFromStatus(data);
  } catch (error) {
    console.error(error);
  }
}

function setSaveStatus(kind, text) {
  if (!text) {
    zoneSaveStatus.hidden = true;
    zoneSaveStatus.textContent = "";
    zoneSaveStatus.className = "badge zone-save-badge";
    return;
  }

  zoneSaveStatus.hidden = false;
  zoneSaveStatus.textContent = text;
  const tone =
    kind === "saved" ? "badge-live" : kind === "saving" ? "badge-saving" : "badge-error";
  zoneSaveStatus.className = `badge zone-save-badge ${tone}`;
}

async function saveSettings(payload) {
  setSaveStatus("saving", "Saving");

  try {
    const response = await fetch("/api/settings", {
      method: "POST",
      headers: { "Content-Type": "application/json" },
      body: JSON.stringify(payload),
    });
    const data = await response.json().catch(() => ({}));
    if (!response.ok) {
      throw new Error(data.error || `HTTP ${response.status}`);
    }
    setSaveStatus("saved", "Saved on device");
    if (data.park_min_ft != null) {
      parkMinSlider.value = Number(data.park_min_ft).toFixed(1);
    }
    if (data.park_max_ft != null) {
      parkMaxSlider.value = Number(data.park_max_ft).toFixed(1);
    }
    applyZoneColors(data);
    updateZoneUi();
  } catch (error) {
    setSaveStatus("error", error.message || "Save failed");
  }
}

async function saveZoneSettings() {
  const { minVal, maxVal } = clampZoneValues();
  await saveSettings({
    park_min_ft: minVal,
    park_max_ft: maxVal,
  });
}

async function saveZoneColors() {
  colorDirty = false;
  await saveSettings(currentZoneColors());
}

function bindZoneControls() {
  const onInput = (which) => {
    zoneDirty = which;
    setSaveStatus("", "");
    updateZoneUi();
  };

  parkMinSlider.addEventListener("input", () => onInput("min"));
  parkMaxSlider.addEventListener("input", () => onInput("max"));

  const onRelease = () => {
    zoneDirty = false;
    void saveZoneSettings();
  };

  parkMinSlider.addEventListener("change", onRelease);
  parkMaxSlider.addEventListener("change", onRelease);
}

function bindColorControls() {
  const openPicker = (card) => {
    const input = card.querySelector(".color-input");
    if (input) {
      input.click();
    }
  };

  insightCards.forEach((card) => {
    card.addEventListener("click", () => openPicker(card));
    card.addEventListener("keydown", (event) => {
      if (event.key === "Enter" || event.key === " ") {
        event.preventDefault();
        openPicker(card);
      }
    });
  });

  [colorTooCloseInput, colorParkInput, colorClearInput].forEach((input) => {
    input.addEventListener("click", (event) => {
      event.stopPropagation();
    });
    input.addEventListener("input", () => {
      colorDirty = true;
      applyZoneColors(currentZoneColors());
    });
    input.addEventListener("change", () => {
      void saveZoneColors();
    });
  });
}

function bindOtaDialog() {
  otaOpenButton.addEventListener("click", () => {
    otaDialog.showModal();
  });

  const closeDialog = () => {
    if (!otaBusy) {
      otaDialog.close();
    }
  };

  otaCloseButton.addEventListener("click", closeDialog);
  otaDialog.addEventListener("cancel", (event) => {
    if (otaBusy) {
      event.preventDefault();
    }
  });
  otaDialog.addEventListener("click", (event) => {
    if (event.target === otaDialog) {
      closeDialog();
    }
  });
}

function updateSummary(data) {
  const spots = data.spots || [];
  const occupied = spots.filter((spot) => spot.occupied).length;
  const available = Math.max(spots.length - occupied, 0);

  occupiedCount.textContent = occupied;
  availableCount.textContent = available;
  detectRange.textContent = data.detect_ft ? `${Number(data.detect_ft).toFixed(1)} ft` : "7 ft";
}

async function refreshStatus() {
  try {
    const response = await fetch("/api/status", { cache: "no-store" });
    if (!response.ok) {
      throw new Error(`HTTP ${response.status}`);
    }

    const data = await response.json();
    const spots = data.spots || [];
    const primary = spots[0];
    liveDistanceFt =
      primary && primary.valid && primary.distance_ft != null ? Number(primary.distance_ft) : null;
    renderSpots(spots);
    updateSummary(data);
    applyZoneFromStatus(data);
    updateZoneUi();

    connectionStatus.textContent = "Live";
    connectionStatus.className = "badge badge-live";
    lastUpdated.textContent = `Updated ${new Date().toLocaleTimeString()}`;
  } catch (error) {
    connectionStatus.textContent = "Offline";
    connectionStatus.className = "badge badge-error";
    lastUpdated.textContent = "Unable to reach device";
    console.error(error);
  }
}

function setUpdateControlsDisabled(disabled) {
  otaBusy = disabled;
  otaCloseButton.disabled = disabled;
  updateForms.forEach((form) => {
    Array.from(form.elements).forEach((control) => {
      control.disabled = disabled;
    });
  });
}

function waitForDevice() {
  updateStatus.textContent = "Waiting for device to restart…";
  let attempts = 0;

  const reconnectTimer = setInterval(async () => {
    attempts += 1;
    try {
      const response = await fetch(`/api/status?ota=${Date.now()}`, { cache: "no-store" });
      if (response.ok) {
        clearInterval(reconnectTimer);
        window.location.reload();
      }
    } catch (error) {
      // A connection failure is expected while the ESP32 reboots.
    }

    if (attempts >= 45) {
      clearInterval(reconnectTimer);
      updateStatus.textContent = "Restart timed out; reload this page when the device is online";
      setUpdateControlsDisabled(false);
    }
  }, 2000);
}

function uploadImage(kind, file) {
  const endpoint = `/api/update/${kind}`;
  const formData = new FormData();
  formData.append("update", file, file.name);

  setUpdateControlsDisabled(true);
  clearInterval(refreshTimer);
  updateStatus.textContent = `Uploading ${kind}…`;
  updateProgress.classList.add("is-active");
  updateProgress.setAttribute("aria-hidden", "false");
  updateProgressBar.style.width = "0%";

  const request = new XMLHttpRequest();
  request.open("POST", endpoint);
  request.upload.addEventListener("progress", (event) => {
    if (event.lengthComputable) {
      const percent = Math.round((event.loaded / event.total) * 100);
      updateProgressBar.style.width = `${percent}%`;
      updateStatus.textContent = `Uploading ${kind}: ${percent}%`;
    }
  });
  request.addEventListener("load", () => {
    let result = {};
    try {
      result = JSON.parse(request.responseText);
    } catch (error) {
      result.error = request.responseText || `HTTP ${request.status}`;
    }

    if (request.status >= 200 && request.status < 300 && result.ok) {
      updateProgressBar.style.width = "100%";
      waitForDevice();
      return;
    }

    updateStatus.textContent = `Update failed: ${result.error || `HTTP ${request.status}`}`;
    setUpdateControlsDisabled(false);
    refreshTimer = setInterval(refreshStatus, REFRESH_MS);
  });
  request.addEventListener("error", () => {
    updateStatus.textContent = "Upload connection failed";
    setUpdateControlsDisabled(false);
    refreshTimer = setInterval(refreshStatus, REFRESH_MS);
  });
  request.send(formData);
}

updateForms.forEach((form) => {
  form.addEventListener("submit", (event) => {
    event.preventDefault();
    const kind = form.dataset.updateKind;
    const file = form.querySelector('input[type="file"]').files[0];
    const expectedFilename = kind === "filesystem" ? "littlefs.bin" : "firmware.bin";

    if (!file || file.name.toLowerCase() !== expectedFilename) {
      updateStatus.textContent = `Select ${expectedFilename} for this update`;
      return;
    }

    if (!window.confirm(`Upload ${file.name} as the ${kind} image? The device will reboot.`)) {
      return;
    }

    uploadImage(kind, file);
  });
});

bindZoneControls();
bindColorControls();
bindOtaDialog();
applyZoneColors(DEFAULT_COLORS);
updateZoneUi();
void loadSettings();
refreshStatus();
refreshTimer = setInterval(refreshStatus, REFRESH_MS);
