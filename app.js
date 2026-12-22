/*
 * MIT HOSPITAL - Frontend Controller
 * Connects seamlessly to the Python + C server when running via server.py,
 * and falls back gracefully to local browser storage if opened directly as a file.
 */

const STORAGE_KEY = "mit_hospital_portal_v2";

let state = {
  patients: [],
  history: [],
  next_id: 1006,
  usingBackend: false,
};

const DEFAULT_PATIENTS = [
  { id: 1001, name: "Ramesh Kulkarni", age: 64, gender: "Male", department: "Cardiology", symptoms: "Chest tightness and shortness of breath", priority: 1, arrival_time: "09:10 AM" },
  { id: 1002, name: "Ananya Deshmukh", age: 28, gender: "Female", department: "Emergency", symptoms: "High fever with severe dehydration", priority: 1, arrival_time: "09:18 AM" },
  { id: 1003, name: "Vikram Hegde", age: 45, gender: "Male", department: "Orthopedics", symptoms: "Suspected right wrist fracture after fall", priority: 2, arrival_time: "09:25 AM" },
  { id: 1004, name: "Meera Nair", age: 8, gender: "Female", department: "Pediatrics", symptoms: "Persistent earache and mild fever", priority: 2, arrival_time: "09:32 AM" },
  { id: 1005, name: "Suresh Gowda", age: 52, gender: "Male", department: "General Medicine", symptoms: "Routine blood pressure follow-up", priority: 3, arrival_time: "09:40 AM" },
];

const DEFAULT_HISTORY = [
  { id: 999, name: "Deepak Shetty", age: 58, gender: "Male", department: "Cardiology", symptoms: "Routine ECG review", priority: 2, arrival_time: "08:45 AM", discharged_time: "09:05 AM" },
  { id: 998, name: "Kavitha Rao", age: 36, gender: "Female", department: "General Medicine", symptoms: "Seasonal flu consultation", priority: 3, arrival_time: "08:30 AM", discharged_time: "08:55 AM" },
];

/* ---------------- Helpers ---------------- */

function getCurrentTimeLabel() {
  return new Date().toLocaleTimeString("en-US", { hour: "2-digit", minute: "2-digit", hour12: true });
}

function priorityLabel(p) {
  if (Number(p) === 1) return "Emergency";
  if (Number(p) === 2) return "Urgent";
  return "Regular";
}

function escapeHtml(str) {
  return String(str ?? "")
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;");
}

function showToast(message, isError = false) {
  const container = document.getElementById("toastContainer");
  const el = document.createElement("div");
  el.className = "toast" + (isError ? " toast-error" : "");
  el.textContent = message;
  container.appendChild(el);
  setTimeout(() => {
    el.style.opacity = "0";
    el.style.transform = "translateY(8px)";
    el.style.transition = "all 0.2s ease";
    setTimeout(() => el.remove(), 220);
  }, 3000);
}

/* ---------------- Local Fallback Storage ---------------- */

function loadLocalState() {
  try {
    const saved = localStorage.getItem(STORAGE_KEY);
    if (saved) {
      const parsed = JSON.parse(saved);
      state.patients = parsed.patients || [];
      state.history = parsed.history || [];
      state.next_id = parsed.next_id || 1006;
      return;
    }
  } catch (_) {}
  state.patients = DEFAULT_PATIENTS.map((p) => ({ ...p }));
  state.history = DEFAULT_HISTORY.map((h) => ({ ...h }));
  state.next_id = 1006;
  saveLocalState();
}

function saveLocalState() {
  try {
    localStorage.setItem(
      STORAGE_KEY,
      JSON.stringify({ patients: state.patients, history: state.history, next_id: state.next_id })
    );
  } catch (_) {}
}

function insertLocalPriority(patient) {
  const idx = state.patients.findIndex((p) => p.priority > patient.priority);
  if (idx === -1) state.patients.push(patient);
  else state.patients.splice(idx, 0, patient);
}

/* ---------------- Backend API Bridge ---------------- */

async function apiRequest(url, options = {}) {
  if (window.location.protocol === "file:") {
    throw new Error("FILE_MODE");
  }
  const resp = await fetch(url, {
    headers: { "Content-Type": "application/json" },
    ...options,
  });
  if (!resp.ok) throw new Error("HTTP_" + resp.status);
  return resp.json();
}

async function initPortal() {
  const label = document.getElementById("connectionLabel");
  try {
    const data = await apiRequest("/api/state");
    if (data && data.ok) {
      state.usingBackend = true;
      state.patients = data.patients || [];
      state.history = data.history || [];
      state.next_id = data.next_id || 1006;
      label.textContent = "Hospital Server Connected";
      renderAll();
      return;
    }
  } catch (_) {}

  state.usingBackend = false;
  label.textContent = "Reception Desk Active";
  loadLocalState();
  renderAll();
}

/* ---------------- Operations ---------------- */

async function handleRegister(e) {
  e.preventDefault();
  const name = document.getElementById("patientName").value.trim();
  const age = parseInt(document.getElementById("patientAge").value, 10);
  const gender = document.getElementById("patientGender").value;
  const department = document.getElementById("patientDept").value;
  const symptoms = document.getElementById("patientSymptoms").value.trim() || "General consultation";
  const priority = parseInt(document.querySelector('input[name="priority"]:checked').value, 10);
  const arrival_time = getCurrentTimeLabel();

  if (!name || Number.isNaN(age)) {
    showToast("Please enter patient name and valid age.", true);
    return;
  }

  if (state.usingBackend) {
    try {
      const data = await apiRequest("/api/register", {
        method: "POST",
        body: JSON.stringify({ name, age, gender, department, symptoms, priority, arrival_time }),
      });
      if (data.ok) {
        state.patients = data.patients;
        state.history = data.history;
        state.next_id = data.next_id;
        showToast(data.message);
      } else {
        showToast(data.message || "Could not register patient.", true);
      }
    } catch (_) {
      showToast("Unable to reach hospital server.", true);
    }
  } else {
    const newPatient = {
      id: state.next_id++,
      name,
      age,
      gender,
      department,
      symptoms,
      priority,
      arrival_time,
    };
    insertLocalPriority(newPatient);
    saveLocalState();
    showToast(`Patient ${name} registered (Token #${newPatient.id})`);
  }

  document.getElementById("registerForm").reset();
  document.querySelector('input[name="priority"][value="3"]').checked = true;
  renderAll();
}

async function handleCallNext() {
  if (state.patients.length === 0) {
    showToast("No patients are currently waiting.", true);
    return;
  }

  if (state.usingBackend) {
    const data = await apiRequest("/api/call-next", { method: "POST", body: "{}" });
    if (data.ok) {
      state.patients = data.patients;
      state.history = data.history;
      showToast(data.message);
    } else {
      showToast(data.message, true);
    }
  } else {
    const nextP = state.patients.shift();
    state.history.unshift({ ...nextP, discharged_time: getCurrentTimeLabel() });
    saveLocalState();
    showToast(`${nextP.name} (Token #${nextP.id}) called for consultation`);
  }
  renderAll();
}

async function handleUndo() {
  if (state.history.length === 0) {
    showToast("No recent discharge available to undo.", true);
    return;
  }

  if (state.usingBackend) {
    const data = await apiRequest("/api/undo", { method: "POST", body: "{}" });
    if (data.ok) {
      state.patients = data.patients;
      state.history = data.history;
      showToast(data.message);
    } else {
      showToast(data.message, true);
    }
  } else {
    const restored = state.history.shift();
    delete restored.discharged_time;
    insertLocalPriority(restored);
    saveLocalState();
    showToast(`${restored.name} (Token #${restored.id}) returned to waiting list`);
  }
  renderAll();
}

async function handleRemove(id) {
  if (state.usingBackend) {
    const data = await apiRequest("/api/remove", {
      method: "POST",
      body: JSON.stringify({ id }),
    });
    if (data.ok) {
      state.patients = data.patients;
      state.history = data.history;
      showToast(data.message);
    }
  } else {
    state.patients = state.patients.filter((p) => p.id !== id);
    saveLocalState();
    showToast(`Token #${id} removed from waiting list`);
  }
  renderAll();
}

async function handlePriorityChange(id, newPriority) {
  const prio = parseInt(newPriority, 10);
  if (state.usingBackend) {
    const data = await apiRequest("/api/priority", {
      method: "POST",
      body: JSON.stringify({ id, priority: prio }),
    });
    if (data.ok) {
      state.patients = data.patients;
      state.history = data.history;
      showToast(data.message);
    }
  } else {
    const idx = state.patients.findIndex((p) => p.id === id);
    if (idx !== -1) {
      const [pat] = state.patients.splice(idx, 1);
      pat.priority = prio;
      insertLocalPriority(pat);
      saveLocalState();
      showToast(`Updated urgency level for Token #${id}`);
    }
  }
  renderAll();
}

async function handleSortChange() {
  const mode = document.getElementById("sortSelect").value;
  if (state.usingBackend) {
    const data = await apiRequest("/api/sort", {
      method: "POST",
      body: JSON.stringify({ mode }),
    });
    if (data.ok) {
      state.patients = data.patients;
      state.history = data.history;
    }
  } else {
    if (mode === "priority") {
      state.patients.sort((a, b) => a.priority - b.priority || a.id - b.id);
    } else if (mode === "age_desc") {
      state.patients.sort((a, b) => b.age - a.age);
    } else if (mode === "age_asc") {
      state.patients.sort((a, b) => a.age - b.age);
    } else if (mode === "name") {
      state.patients.sort((a, b) => a.name.localeCompare(b.name));
    }
    saveLocalState();
  }
  renderAll();
}

async function handleReset() {
  if (state.usingBackend) {
    const data = await apiRequest("/api/reset", { method: "POST", body: "{}" });
    if (data.ok) {
      state.patients = data.patients;
      state.history = data.history;
      state.next_id = data.next_id;
      showToast(data.message);
    }
  } else {
    state.patients = DEFAULT_PATIENTS.map((p) => ({ ...p }));
    state.history = DEFAULT_HISTORY.map((h) => ({ ...h }));
    state.next_id = 1006;
    saveLocalState();
    showToast("Sample hospital records restored");
  }
  document.getElementById("sortSelect").value = "priority";
  document.getElementById("filterPriority").value = "all";
  document.getElementById("searchInput").value = "";
  renderAll();
}

/* ---------------- Rendering ---------------- */

function renderStats() {
  const em = state.patients.filter((p) => Number(p.priority) === 1).length;
  const ur = state.patients.filter((p) => Number(p.priority) === 2).length;
  const re = state.patients.filter((p) => Number(p.priority) === 3).length;

  document.getElementById("statTotal").textContent = state.patients.length;
  document.getElementById("statEmergency").textContent = em;
  document.getElementById("statUrgent").textContent = ur;
  document.getElementById("statRegular").textContent = re;
  document.getElementById("statDischarged").textContent = state.history.length;
}

function renderNextPatient() {
  const body = document.getElementById("nextPatientBody");
  const badge = document.getElementById("nextTokenBadge");
  const callBtn = document.getElementById("callNextBtn");
  const undoBtn = document.getElementById("undoBtn");

  undoBtn.disabled = state.history.length === 0;

  if (state.patients.length === 0) {
    badge.textContent = "Queue Clear";
    callBtn.disabled = true;
    body.innerHTML = `<div class="next-empty">All waiting patients have been attended to.</div>`;
    return;
  }

  const p = state.patients[0];
  callBtn.disabled = false;
  badge.textContent = `Token #${p.id} · ${priorityLabel(p.priority)}`;
  body.innerHTML = `
    <div class="next-patient-name">${escapeHtml(p.name)}</div>
    <div class="next-patient-meta">
      <span>${escapeHtml(p.age)} yrs &middot; ${escapeHtml(p.gender)}</span>
      <span>&bull;</span>
      <span>${escapeHtml(p.department)}</span>
      <span>&bull;</span>
      <span>Checked in at ${escapeHtml(p.arrival_time)}</span>
    </div>
    <div class="next-patient-symptoms">Notes: ${escapeHtml(p.symptoms)}</div>
  `;
}

function renderQueueTable() {
  const tbody = document.getElementById("queueTableBody");
  const q = document.getElementById("searchInput").value.trim().toLowerCase();
  const filterP = document.getElementById("filterPriority").value;

  const filtered = state.patients.filter((p) => {
    if (filterP !== "all" && String(p.priority) !== filterP) return false;
    if (!q) return true;
    return (
      p.name.toLowerCase().includes(q) ||
      p.department.toLowerCase().includes(q) ||
      p.symptoms.toLowerCase().includes(q) ||
      String(p.id).includes(q)
    );
  });

  if (filtered.length === 0) {
    tbody.innerHTML = `<tr><td colspan="6" class="empty-cell">No waiting patients match your current view.</td></tr>`;
    return;
  }

  tbody.innerHTML = filtered
    .map(
      (p) => `
      <tr>
        <td><span class="token-badge">#${p.id}</span></td>
        <td>
          <div class="p-name">${escapeHtml(p.name)}</div>
          <div class="p-sub">${escapeHtml(p.age)} yrs &middot; ${escapeHtml(p.gender)} &mdash; ${escapeHtml(p.symptoms)}</div>
        </td>
        <td>${escapeHtml(p.department)}</td>
        <td>
          <span class="badge badge-${p.priority}">${priorityLabel(p.priority)}</span>
        </td>
        <td>${escapeHtml(p.arrival_time)}</td>
        <td class="text-right">
          <div class="row-actions">
            <select class="prio-mini-select" aria-label="Change urgency for ${escapeHtml(p.name)}" onchange="handlePriorityChange(${p.id}, this.value)">
              <option value="1" ${Number(p.priority) === 1 ? "selected" : ""}>Emergency</option>
              <option value="2" ${Number(p.priority) === 2 ? "selected" : ""}>Urgent</option>
              <option value="3" ${Number(p.priority) === 3 ? "selected" : ""}>Regular</option>
            </select>
            <button type="button" class="btn-remove" onclick="handleRemove(${p.id})">Remove</button>
          </div>
        </td>
      </tr>`
    )
    .join("");
}

function renderHistory() {
  const container = document.getElementById("historyList");
  const chip = document.getElementById("historyCountChip");
  chip.textContent = `${state.history.length} record${state.history.length === 1 ? "" : "s"}`;

  if (state.history.length === 0) {
    container.innerHTML = `<div class="empty-cell">No consultations completed yet today.</div>`;
    return;
  }

  container.innerHTML = state.history
    .map(
      (h) => `
      <div class="history-item">
        <div class="history-left">
          <span class="token-badge">#${h.id}</span>
          <div>
            <div class="p-name">${escapeHtml(h.name)} <span style="font-weight:500;color:#64748b;">(${escapeHtml(h.age)} yrs, ${escapeHtml(h.department)})</span></div>
            <div class="p-sub">${escapeHtml(h.symptoms)}</div>
          </div>
        </div>
        <div class="history-time">
          <div><span class="badge badge-${h.priority}">${priorityLabel(h.priority)}</span></div>
          <div style="margin-top:4px;">Completed: ${escapeHtml(h.discharged_time || "Today")}</div>
        </div>
      </div>`
    )
    .join("");
}

function renderAll() {
  renderStats();
  renderNextPatient();
  renderQueueTable();
  renderHistory();
}

/* ---------------- Live Clock ---------------- */

function updateClock() {
  const now = new Date();
  document.getElementById("liveTime").textContent = now.toLocaleTimeString("en-US", {
    hour: "2-digit",
    minute: "2-digit",
    second: "2-digit",
    hour12: true,
  });
  document.getElementById("liveDate").textContent = now.toLocaleDateString("en-IN", {
    weekday: "short",
    day: "2-digit",
    month: "short",
    year: "numeric",
  });
}

/* ---------------- Event Listeners ---------------- */

document.addEventListener("DOMContentLoaded", () => {
  updateClock();
  setInterval(updateClock, 1000);

  document.getElementById("registerForm").addEventListener("submit", handleRegister);
  document.getElementById("callNextBtn").addEventListener("click", handleCallNext);
  document.getElementById("undoBtn").addEventListener("click", handleUndo);
  document.getElementById("searchInput").addEventListener("input", renderQueueTable);
  document.getElementById("filterPriority").addEventListener("change", renderQueueTable);
  document.getElementById("sortSelect").addEventListener("change", handleSortChange);
  document.getElementById("resetDemoBtn").addEventListener("click", handleReset);

  initPortal();
});
