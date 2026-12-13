// ============================================================================
// VridhaMitra Phase 1 — Redesigned Dashboard Controller
// ============================================================================

let currentAdmin = null;
let veteransCache = [];
let publicConfig = {
    google_maps_configured: false,
    google_maps_api_key: "",
    map_default_lat: 20.0059,
    map_default_lng: 73.7602,
    map_default_zoom: 12
};

// Chart.js instances
const charts = {
    reg: null,
    blood: null,
    age: null,
    family: null,
    emergency: null
};

// Google Maps state
let gMap = null;
let gMarkers = [];
let gInfoWindow = null;
let googleMapsScriptLoaded = false;
let googleMapsLoading = false;
let locationsCache = [];

function toggleSidebar() {
    document.getElementById("vmSidebar")?.classList.toggle("open");
}

function switchTab(tabName, btnEl) {
    document.querySelectorAll(".vm-tab").forEach((el) => el.classList.add("d-none"));
    document.getElementById(`tab-${tabName}`)?.classList.remove("d-none");

    document.querySelectorAll(".vm-nav-btn[data-tab]").forEach((b) => b.classList.remove("active"));
    if (btnEl) btnEl.classList.add("active");

    const titles = {
        overview: ["Dashboard Overview", "Monitor veteran registrations, family coverage, and locations"],
        register: ["Register Veteran", "Create a new veteran medical profile and family contact list"],
        veterans: ["Veterans Directory", "Search, sort, view, and manage registered veteran records"],
        family: ["Family Contacts", "Manage primary and secondary contacts linked to each veteran"],
        map: ["Google Maps View", "Registered veteran locations, coordinates, and map markers"],
        admin: ["Admin & Settings", "Manage administrator profile, organization settings, and emergency history"]
    };
    const [title, sub] = titles[tabName] || ["Dashboard", ""];
    document.getElementById("pageTitle").textContent = title;
    document.getElementById("pageSubtitle").textContent = sub;

    // Close mobile sidebar after selection
    document.getElementById("vmSidebar")?.classList.remove("open");

    if (tabName === "veterans") loadVeteransDirectory();
    if (tabName === "family") loadFamilyTable();
    if (tabName === "map") initOrRefreshGoogleMapSection();
    if (tabName === "admin") loadAdminSection();
}

function confirmDialog(title, message) {
    return new Promise((resolve) => {
        const modalEl = document.getElementById("confirmModal");
        if (!modalEl || !window.bootstrap) {
            resolve(window.confirm(message));
            return;
        }
        document.getElementById("confirmModalTitle").textContent = title;
        document.getElementById("confirmModalBody").textContent = message;

        const proceedBtn = document.getElementById("confirmModalProceedBtn");
        const modal = new window.bootstrap.Modal(modalEl);
        let settled = false;

        const onConfirm = () => { settled = true; cleanup(); modal.hide(); resolve(true); };
        const onHide = () => { if (!settled) { cleanup(); resolve(false); } };
        const cleanup = () => {
            proceedBtn.removeEventListener("click", onConfirm);
            modalEl.removeEventListener("hidden.bs.modal", onHide);
        };

        proceedBtn.addEventListener("click", onConfirm);
        modalEl.addEventListener("hidden.bs.modal", onHide);
        modal.show();
    });
}

// ============================================================================
// Initialization
// ============================================================================
(async function initDashboard() {
    currentAdmin = await VridhaAuth.ensureAuthenticated();
    if (!currentAdmin) return;

    const name = currentAdmin.full_name || currentAdmin.username || "Admin";
    document.getElementById("sidebarUserName").textContent = name;
    document.getElementById("sidebarUserDesignation").textContent = currentAdmin.designation || "System Administrator";
    document.getElementById("sidebarAvatar").textContent = name.charAt(0).toUpperCase();

    // Initialize one default family member row in Registration form
    addFamilyRowToRegForm(true);

    try {
        const cfgResp = await fetch(`${API_BASE_URL}/public/config`);
        if (cfgResp.ok) {
            publicConfig = await cfgResp.json();
        }
    } catch (e) {}

    await refreshAllDashboardData();

    const params = new URLSearchParams(window.location.search);
    const reqTab = params.get("tab");
    if (reqTab) {
        const btn = document.querySelector(`.vm-nav-btn[data-tab="${reqTab}"]`);
        if (btn) switchTab(reqTab, btn);
    }
})();

async function refreshAllDashboardData() {
    await Promise.all([
        loadOverviewStats(),
        loadChartsData(),
        loadRecentActivity(),
        loadVeteransDirectory()
    ]);
}

// ============================================================================
// Overview Stats, Chart.js Visualizations & Recent Activity
// ============================================================================
async function loadOverviewStats() {
    try {
        const resp = await VridhaAuth.apiFetch("/dashboard/stats");
        if (!resp.ok) return;
        const st = await resp.json();
        document.getElementById("statTotalVeterans").textContent = st.total_veterans ?? 0;
        document.getElementById("statTotalFamily").textContent = st.total_family_members ?? 0;
        document.getElementById("statActiveVeterans").textContent = st.active_veterans ?? 0;
        document.getElementById("statWithFamily").textContent = st.veterans_with_family ?? 0;
        document.getElementById("statWithLocation").textContent = st.veterans_with_location ?? 0;
        document.getElementById("statWithCoordsSub").textContent = `${st.veterans_with_coordinates ?? 0} with GPS`;
        document.getElementById("statRecentReg").textContent = st.recent_registrations ?? 0;
        document.getElementById("statEmergCount").textContent = st.emergency_history_count ?? 0;
    } catch (e) {}
}

function toggleChartState(hasData, emptyId, wrapId) {
    const emptyEl = document.getElementById(emptyId);
    const wrapEl = document.getElementById(wrapId);
    if (emptyEl) emptyEl.classList.toggle("d-none", hasData);
    if (wrapEl) wrapEl.classList.toggle("d-none", !hasData);
}

function destroyChart(key) {
    if (charts[key]) {
        charts[key].destroy();
        charts[key] = null;
    }
}

async function loadChartsData() {
    if (!window.Chart) return;
    try {
        const resp = await VridhaAuth.apiFetch("/dashboard/charts");
        if (!resp.ok) return;
        const data = await resp.json();

        // 1. Registrations Over Time (Line)
        const regSeries = data.registrations_over_time || [];
        toggleChartState(regSeries.length > 0, "chartRegEmpty", "chartRegWrap");
        destroyChart("reg");
        if (regSeries.length > 0) {
            charts.reg = new window.Chart(document.getElementById("chartRegistrations"), {
                type: "line",
                data: {
                    labels: regSeries.map((p) => p.label),
                    datasets: [{
                        label: "Veterans Registered",
                        data: regSeries.map((p) => p.count),
                        borderColor: "#0d9488",
                        backgroundColor: "rgba(13, 148, 136, 0.14)",
                        fill: true,
                        tension: 0.3,
                        pointRadius: 5,
                        pointBackgroundColor: "#0f2942"
                    }]
                },
                options: {
                    responsive: true,
                    maintainAspectRatio: false,
                    plugins: { legend: { display: false } },
                    scales: { y: { beginAtZero: true, ticks: { stepSize: 1, precision: 0 } } }
                }
            });
        }

        // 2. Blood Group Distribution (Doughnut)
        const bloodSeries = data.blood_group_distribution || [];
        toggleChartState(bloodSeries.length > 0, "chartBloodEmpty", "chartBloodWrap");
        destroyChart("blood");
        if (bloodSeries.length > 0) {
            charts.blood = new window.Chart(document.getElementById("chartBloodGroup"), {
                type: "doughnut",
                data: {
                    labels: bloodSeries.map((p) => p.label),
                    datasets: [{
                        data: bloodSeries.map((p) => p.count),
                        backgroundColor: ["#dc2626", "#ef4444", "#0d9488", "#0284c7", "#f59e0b", "#7c3aed", "#10b981", "#64748b"]
                    }]
                },
                options: { responsive: true, maintainAspectRatio: false, plugins: { legend: { position: "bottom" } } }
            });
        }

        // 3. Age-Group Distribution (Bar)
        const ageSeries = data.age_group_distribution || [];
        toggleChartState(ageSeries.length > 0, "chartAgeEmpty", "chartAgeWrap");
        destroyChart("age");
        if (ageSeries.length > 0) {
            charts.age = new window.Chart(document.getElementById("chartAgeGroup"), {
                type: "bar",
                data: {
                    labels: ageSeries.map((p) => p.label),
                    datasets: [{
                        label: "Veterans",
                        data: ageSeries.map((p) => p.count),
                        backgroundColor: "#0f2942",
                        borderRadius: 8
                    }]
                },
                options: {
                    responsive: true,
                    maintainAspectRatio: false,
                    plugins: { legend: { display: false } },
                    scales: { y: { beginAtZero: true, ticks: { stepSize: 1, precision: 0 } } }
                }
            });
        }

        // 4. Family Contact Coverage (Doughnut)
        const famCov = data.family_contact_coverage || { with_family: 0, without_family: 0 };
        const hasFamTotal = (famCov.with_family + famCov.without_family) > 0;
        toggleChartState(hasFamTotal, "chartFamilyEmpty", "chartFamilyWrap");
        destroyChart("family");
        if (hasFamTotal) {
            charts.family = new window.Chart(document.getElementById("chartFamilyCoverage"), {
                type: "doughnut",
                data: {
                    labels: ["With Family Contacts", "Without Family Contacts"],
                    datasets: [{
                        data: [famCov.with_family, famCov.without_family],
                        backgroundColor: ["#10b981", "#f59e0b"]
                    }]
                },
                options: { responsive: true, maintainAspectRatio: false, plugins: { legend: { position: "bottom" } } }
            });
        }

        // 5. Emergency History Summary (Only if actual records exist)
        const hasEmerg = Boolean(data.has_emergency_data) && (data.emergency_status_summary || []).length > 0;
        toggleChartState(hasEmerg, "chartEmergEmpty", "chartEmergWrap");
        destroyChart("emergency");
        if (hasEmerg) {
            const emSeries = data.emergency_status_summary;
            charts.emergency = new window.Chart(document.getElementById("chartEmergencySummary"), {
                type: "doughnut",
                data: {
                    labels: emSeries.map((p) => p.label.toUpperCase()),
                    datasets: [{
                        data: emSeries.map((p) => p.count),
                        backgroundColor: ["#dc2626", "#f59e0b", "#10b981", "#64748b"]
                    }]
                },
                options: { responsive: true, maintainAspectRatio: false, plugins: { legend: { position: "bottom" } } }
            });
        }
    } catch (e) {}
}

async function loadRecentActivity() {
    try {
        const resp = await VridhaAuth.apiFetch("/dashboard/activity?limit=12");
        if (!resp.ok) return;
        const data = await resp.json();
        const items = data.activities || [];
        document.getElementById("activityCountMeta").textContent = `${items.length} recent event(s)`;

        const box = document.getElementById("recentActivityList");
        if (items.length === 0) {
            box.innerHTML = `<div class="p-4 text-center text-muted">No recorded activity yet. Register a veteran to see real timestamped events.</div>`;
            return;
        }

        const iconMap = {
            veteran_registered: ["bg-success", "fa-user-plus"],
            veteran_updated: ["bg-primary", "fa-pen"],
            veteran_deleted: ["bg-danger", "fa-trash"],
            family_added: ["bg-info", "fa-people-roof"],
            admin_created: ["bg-dark", "fa-user-shield"],
            emergency_link_generated: ["bg-teal", "fa-qrcode"],
            emergency_link_regenerated: ["bg-warning", "fa-rotate"],
            emergency_link_revoked: ["bg-danger", "fa-ban"],
            emergency_record: ["bg-warning", "fa-triangle-exclamation"]
        };

        box.innerHTML = items.map((a) => {
            const [bg, ic] = iconMap[a.action_type] || ["bg-secondary", "fa-clock"];
            return `
                <div class="vm-timeline-item">
                    <span class="vm-timeline-dot ${bg}"><i class="fa-solid ${ic}"></i></span>
                    <div class="d-flex justify-content-between align-items-start flex-wrap gap-2">
                        <div>
                            <div class="fw-semibold">${escapeHtml(a.summary)}</div>
                            <small class="text-muted text-uppercase">${escapeHtml(a.entity_type)} • ${escapeHtml(a.entity_id)}</small>
                        </div>
                        <small class="text-muted fw-medium">${escapeHtml(a.timestamp)}</small>
                    </div>
                </div>
            `;
        }).join("");
    } catch (e) {}
}

// ============================================================================
// Multi-Section Veteran Registration
// ============================================================================
function autoCalculateAge(dobId, ageId) {
    const dobVal = document.getElementById(dobId)?.value;
    const ageEl = document.getElementById(ageId);
    if (!dobVal || !ageEl) return;
    const dob = new Date(dobVal);
    if (isNaN(dob.getTime())) return;
    const today = new Date();
    let age = today.getFullYear() - dob.getFullYear();
    const m = today.getMonth() - dob.getMonth();
    if (m < 0 || (m === 0 && today.getDate() < dob.getDate())) age--;
    if (age >= 0 && age <= 130) ageEl.value = age;
}

function addFamilyRowToRegForm(isPrimaryDefault = false) {
    const container = document.getElementById("regFamilyContainer");
    if (!container) return;
    const row = document.createElement("div");
    row.className = "reg-family-row p-3 bg-white border rounded-3";
    row.innerHTML = `
        <div class="d-flex justify-content-between align-items-center mb-2">
            <span class="small fw-bold text-muted">Family Contact</span>
            <button type="button" class="btn btn-sm btn-outline-danger py-0 px-2" onclick="this.closest('.reg-family-row').remove()">Remove</button>
        </div>
        <div class="row g-2">
            <div class="col-md-3">
                <input type="text" class="form-control form-control-sm fam-name" placeholder="Full Name">
            </div>
            <div class="col-md-2">
                <input type="text" class="form-control form-control-sm fam-rel" placeholder="Relationship (e.g. Son)">
            </div>
            <div class="col-md-3">
                <input type="tel" class="form-control form-control-sm fam-mobile" placeholder="Mobile Number">
            </div>
            <div class="col-md-2">
                <input type="email" class="form-control form-control-sm fam-email" placeholder="Email">
            </div>
            <div class="col-md-2">
                <select class="form-select form-select-sm fam-primary">
                    <option value="true" ${isPrimaryDefault ? "selected" : ""}>Primary</option>
                    <option value="false" ${!isPrimaryDefault ? "selected" : ""}>Secondary</option>
                </select>
            </div>
        </div>
    `;
    container.appendChild(row);
}

function resetRegistrationForm() {
    const container = document.getElementById("regFamilyContainer");
    if (container) {
        container.innerHTML = "";
        addFamilyRowToRegForm(true);
    }
    const alertBox = document.getElementById("regFormAlert");
    if (alertBox) alertBox.className = "alert d-none";
}

function captureCurrentCoordsForForm(latInputId, lngInputId) {
    if (!navigator.geolocation) {
        showToast("Browser geolocation is unavailable on this device.", "warning");
        return;
    }
    showToast("Requesting current GPS coordinates...", "info");
    navigator.geolocation.getCurrentPosition(
        (pos) => {
            document.getElementById(latInputId).value = pos.coords.latitude.toFixed(6);
            document.getElementById(lngInputId).value = pos.coords.longitude.toFixed(6);
            showToast("GPS coordinates captured!", "success");
        },
        (err) => {
            showToast("Could not obtain GPS coordinates: " + err.message, "warning");
        },
        { timeout: 6000 }
    );
}

document.getElementById("veteranRegistrationForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const alertEl = document.getElementById("regFormAlert");
    alertEl.className = "alert d-none";

    const fullName = document.getElementById("regFullName").value.trim();
    const ageVal = parseInt(document.getElementById("regAge").value, 10);
    const mobile = document.getElementById("regMobile").value.trim();
    const blood = document.getElementById("regBloodGroup").value;
    const address = document.getElementById("regAddress").value.trim();
    const city = document.getElementById("regCity").value.trim();
    const state = document.getElementById("regState").value.trim();

    if (!fullName || !ageVal || ageVal < 1 || ageVal > 130 || mobile.length < 7 || !blood || !address || !city || !state) {
        alertEl.className = "alert alert-danger";
        alertEl.textContent = "Please complete all required Personal, Medical (Blood Group), and Location fields.";
        return;
    }

    const familyMembers = [];
    document.querySelectorAll("#regFamilyContainer .reg-family-row").forEach((row) => {
        const fn = row.querySelector(".fam-name").value.trim();
        const rel = row.querySelector(".fam-rel").value.trim();
        const mob = row.querySelector(".fam-mobile").value.trim();
        const em = row.querySelector(".fam-email").value.trim();
        const pri = row.querySelector(".fam-primary").value === "true";
        if (fn && mob) {
            familyMembers.push({
                full_name: fn,
                relationship: rel || "Family",
                mobile: mob,
                email: em,
                is_primary: pri
            });
        }
    });

    const latRaw = document.getElementById("regLat").value.trim();
    const lngRaw = document.getElementById("regLng").value.trim();
    const payload = {
        veteran_code: document.getElementById("regVeteranCode").value.trim(),
        full_name: fullName,
        date_of_birth: document.getElementById("regDob").value,
        age: ageVal,
        gender: document.getElementById("regGender").value,
        mobile,
        email: document.getElementById("regEmail").value.trim(),
        blood_group: blood,
        allergies: document.getElementById("regAllergies").value.trim(),
        medical_conditions: document.getElementById("regConditions").value.trim(),
        medical_instructions: document.getElementById("regInstructions").value.trim(),
        address,
        city,
        state,
        postal_code: document.getElementById("regPostal").value.trim(),
        emergency_consent: document.getElementById("regConsent")?.checked ?? true,
        family_members: familyMembers
    };
    if (latRaw !== "" && lngRaw !== "") {
        payload.latitude = parseFloat(latRaw);
        payload.longitude = parseFloat(lngRaw);
    }

    const btn = document.getElementById("regSubmitBtn");
    const orig = btn.innerHTML;
    btn.disabled = true;
    btn.innerHTML = '<span class="spinner-border spinner-border-sm me-2"></span>Saving Record...';

    try {
        const resp = await VridhaAuth.apiFetch("/veterans", {
            method: "POST",
            body: JSON.stringify(payload)
        });
        const data = await resp.json().catch(() => ({}));
        if (!resp.ok) {
            alertEl.className = "alert alert-danger";
            alertEl.textContent = data.detail || "Failed to register veteran.";
        } else {
            const v = data.veteran || {};
            const link = data.emergency_link || {};
            alertEl.className = "alert alert-success";
            alertEl.innerHTML = `<strong>Success!</strong> Registered <strong>${escapeHtml(v.full_name)}</strong> with ID <code>${escapeHtml(v.veteran_code)}</code> (${v.family_count ?? 0} family contact(s) saved).`;
            showToast(`Veteran ${v.veteran_code} registered!`, "success");
            document.getElementById("veteranRegistrationForm").reset();
            resetRegistrationForm();
            alertEl.className = "alert alert-success";
            displayPostRegEmergencyCard(v, link);
            await refreshAllDashboardData();
        }
    } catch (err) {
        alertEl.className = "alert alert-danger";
        alertEl.textContent = "Unable to connect to the VridhaMitra server. Please check that it is running.";
    } finally {
        btn.disabled = false;
        btn.innerHTML = orig;
    }
});

// ============================================================================
// Veterans Directory, Merge Sort, Binary Search, Edit & Delete
// ============================================================================
async function loadVeteransDirectory() {
    const search = document.getElementById("vetSearchInput")?.value.trim() || "";
    const blood = document.getElementById("vetBloodFilter")?.value || "all";
    const status = document.getElementById("vetStatusFilter")?.value || "all";
    const sortBy = document.getElementById("vetSortBy")?.value || "id";
    const order = document.getElementById("vetSortOrder")?.value || "asc";

    const qs = new URLSearchParams({ search, blood_group: blood, status, sort_by: sortBy, order });

    try {
        const resp = await VridhaAuth.apiFetch(`/veterans?${qs.toString()}`);
        if (!resp.ok) return;
        const data = await resp.json();
        const rows = data.veterans || [];
        if (!search && blood === "all" && status === "all") {
            veteransCache = rows;
            syncVeteranSelectors();
        }

        document.getElementById("vetTableMeta").textContent = `${rows.length} record(s)`;
        const tbody = document.getElementById("veteransTableBody");
        if (rows.length === 0) {
            tbody.innerHTML = `<tr><td colspan="8" class="text-center py-4 text-muted">No veteran records found. Click <strong>Register Veteran</strong> to add one.</td></tr>`;
            return;
        }

        tbody.innerHTML = rows.map((v) => `
            <tr>
                <td>
                    <span class="badge bg-primary-subtle text-primary fw-bold">${escapeHtml(v.veteran_code)}</span>
                    <div class="small text-muted">#${v.id}</div>
                </td>
                <td>
                    <div class="fw-semibold">${escapeHtml(v.full_name)}</div>
                    <small class="text-muted">${escapeHtml(v.email || "No email")}</small>
                </td>
                <td>
                    ${v.age} yrs / <span class="badge bg-danger-subtle text-danger">${escapeHtml(v.blood_group)}</span>
                </td>
                <td>${escapeHtml(v.mobile)}</td>
                <td>
                    <div>${escapeHtml(v.city || "-")}, ${escapeHtml(v.state || "-")}</div>
                    <small class="text-muted">${v.has_coordinates ? `${Number(v.latitude).toFixed(4)}, ${Number(v.longitude).toFixed(4)}` : "No GPS"}</small>
                </td>
                <td>
                    <span class="badge bg-info-subtle text-info">${v.family_count ?? 0} contact(s)</span>
                    <div class="small text-muted">${escapeHtml(v.primary_contact_name || "None")}</div>
                </td>
                <td>
                    <span class="badge ${v.is_active ? "bg-success" : "bg-secondary"}">${v.is_active ? "Active" : "Inactive"}</span>
                </td>
                <td class="text-nowrap">
                    <a href="veteran_profile.html?id=${v.id}" class="btn btn-sm btn-outline-primary" title="View Profile"><i class="fa-solid fa-eye"></i></a>
                    <button class="btn btn-sm btn-outline-dark" onclick="openQrManagerModal(${v.id})" title="Emergency QR & Link"><i class="fa-solid fa-qrcode"></i></button>
                    <button class="btn btn-sm btn-outline-secondary" onclick="openEditVeteranModal(${v.id})" title="Edit"><i class="fa-solid fa-pen"></i></button>
                    <button class="btn btn-sm btn-outline-danger" onclick="deleteVeteranRecord(${v.id}, '${escapeHtml(v.full_name)}')" title="Delete"><i class="fa-solid fa-trash"></i></button>
                </td>
            </tr>
        `).join("");
    } catch (e) {}
}

function syncVeteranSelectors() {
    const selectors = [
        document.getElementById("familyVeteranFilter"),
        document.getElementById("modalFamVetId"),
        document.getElementById("mapVeteranSelect")
    ];
    selectors.forEach((sel, idx) => {
        if (!sel) return;
        const prev = sel.value;
        sel.innerHTML = idx === 0
            ? '<option value="">All Veterans</option>'
            : idx === 2
                ? '<option value="">Select Veteran to Focus...</option>'
                : "";
        veteransCache.forEach((v) => {
            const opt = document.createElement("option");
            opt.value = v.id;
            opt.textContent = `${v.full_name} (${v.veteran_code})`;
            sel.appendChild(opt);
        });
        if (prev) sel.value = prev;
    });
}

async function runVeteranBinarySearch() {
    const q = document.getElementById("binarySearchInput")?.value.trim();
    const out = document.getElementById("binarySearchResult");
    if (!q) {
        out.innerHTML = '<span class="text-danger small">Enter a Veteran ID (e.g. 1 or VM-0001).</span>';
        return;
    }
    const resp = await VridhaAuth.apiFetch(`/veterans/search?veteran_id=${encodeURIComponent(q)}`);
    const data = await resp.json().catch(() => ({}));
    if (data.found && data.veteran) {
        out.innerHTML = `
            <span class="badge bg-success">Found ${escapeHtml(data.veteran.veteran_code)}: ${escapeHtml(data.veteran.full_name)}</span>
            <a href="veteran_profile.html?id=${data.veteran.id}" class="btn btn-sm btn-link p-0 ms-2">Open Profile</a>
        `;
    } else {
        out.innerHTML = `<span class="badge bg-secondary">No matching veteran found</span>`;
    }
}

function runGlobalQuickSearch() {
    const q = document.getElementById("globalQuickSearch")?.value.trim() || "";
    const dirSearch = document.getElementById("vetSearchInput");
    if (dirSearch) dirSearch.value = q;
    switchTab("veterans", document.querySelector('.vm-nav-btn[data-tab="veterans"]'));
}

async function openEditVeteranModal(veteranId) {
    const resp = await VridhaAuth.apiFetch(`/veterans/profile?id=${veteranId}`);
    if (!resp.ok) {
        showToast("Could not load veteran record.", "danger");
        return;
    }
    const v = await resp.json();
    document.getElementById("editVetId").value = v.id;
    document.getElementById("editVetCodeBadge").textContent = v.veteran_code;
    document.getElementById("editFullName").value = v.full_name || "";
    document.getElementById("editDob").value = v.date_of_birth || "";
    document.getElementById("editAge").value = v.age || "";
    document.getElementById("editGender").value = v.gender || "Male";
    document.getElementById("editMobile").value = v.mobile || "";
    document.getElementById("editEmail").value = v.email || "";
    document.getElementById("editBloodGroup").value = v.blood_group || "Unknown";
    document.getElementById("editStatus").value = v.is_active ? "true" : "false";
    document.getElementById("editPostal").value = v.postal_code || "";
    document.getElementById("editAllergies").value = v.allergies || "";
    document.getElementById("editConditions").value = v.medical_conditions || "";
    document.getElementById("editInstructions").value = v.medical_instructions || "";
    document.getElementById("editAddress").value = v.address || "";
    document.getElementById("editCity").value = v.city || "";
    document.getElementById("editState").value = v.state || "";
    document.getElementById("editLat").value = v.has_coordinates ? v.latitude : "";
    document.getElementById("editLng").value = v.has_coordinates ? v.longitude : "";
    const editConsentEl = document.getElementById("editConsent");
    if (editConsentEl) editConsentEl.checked = v.emergency_consent !== false;

    new window.bootstrap.Modal(document.getElementById("editVeteranModal")).show();
}

document.getElementById("editVeteranForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const id = parseInt(document.getElementById("editVetId").value, 10);
    const latStr = document.getElementById("editLat").value.trim();
    const lngStr = document.getElementById("editLng").value.trim();

    const payload = {
        id,
        full_name: document.getElementById("editFullName").value.trim(),
        date_of_birth: document.getElementById("editDob").value,
        age: parseInt(document.getElementById("editAge").value, 10),
        gender: document.getElementById("editGender").value,
        mobile: document.getElementById("editMobile").value.trim(),
        email: document.getElementById("editEmail").value.trim(),
        blood_group: document.getElementById("editBloodGroup").value,
        is_active: document.getElementById("editStatus").value === "true",
        postal_code: document.getElementById("editPostal").value.trim(),
        allergies: document.getElementById("editAllergies").value.trim(),
        medical_conditions: document.getElementById("editConditions").value.trim(),
        medical_instructions: document.getElementById("editInstructions").value.trim(),
        address: document.getElementById("editAddress").value.trim(),
        city: document.getElementById("editCity").value.trim(),
        state: document.getElementById("editState").value.trim(),
        emergency_consent: document.getElementById("editConsent")?.checked ?? true
    };

    if (latStr !== "" && lngStr !== "") {
        payload.latitude = parseFloat(latStr);
        payload.longitude = parseFloat(lngStr);
    } else {
        payload.clear_coordinates = true;
    }

    const resp = await VridhaAuth.apiFetch("/veterans/update", {
        method: "PUT",
        body: JSON.stringify(payload)
    });
    const data = await resp.json().catch(() => ({}));
    if (resp.ok) {
        window.bootstrap.Modal.getInstance(document.getElementById("editVeteranModal"))?.hide();
        showToast("Veteran updated safely!", "success");
        await refreshAllDashboardData();
    } else {
        showToast(data.detail || "Failed to update veteran.", "danger");
    }
});

async function deleteVeteranRecord(id, name) {
    const ok = await confirmDialog(
        "Delete Veteran Record",
        `Are you sure you want to permanently delete ${name} (#${id}) and their linked family contacts?`
    );
    if (!ok) return;

    const resp = await VridhaAuth.apiFetch(`/veterans/delete?id=${id}`, { method: "DELETE" });
    const data = await resp.json().catch(() => ({}));
    if (resp.ok) {
        showToast(`Deleted veteran record (${data.deleted_family_members ?? 0} linked family contact(s) removed).`, "success");
        await refreshAllDashboardData();
    } else {
        showToast(data.detail || "Deletion failed.", "danger");
    }
}

// ============================================================================
// Family Member Management
// ============================================================================
async function loadFamilyTable() {
    const vetFilter = document.getElementById("familyVeteranFilter")?.value || "";
    const qs = vetFilter ? `?veteran_id=${encodeURIComponent(vetFilter)}` : "";
    try {
        const resp = await VridhaAuth.apiFetch(`/family${qs}`);
        if (!resp.ok) return;
        const data = await resp.json();
        const rows = data.family_members || [];
        document.getElementById("familyTableMeta").textContent = `${rows.length} contact(s)`;

        const tbody = document.getElementById("familyTableBody");
        if (rows.length === 0) {
            tbody.innerHTML = '<tr><td colspan="7" class="text-center py-4 text-muted">No family contacts found.</td></tr>';
            return;
        }
        tbody.innerHTML = rows.map((f) => `
            <tr>
                <td class="fw-bold">#${f.id}</td>
                <td class="fw-semibold">${escapeHtml(f.full_name)}</td>
                <td>
                    <a href="veteran_profile.html?id=${f.veteran_id}" class="text-decoration-none fw-semibold">${escapeHtml(f.veteran_name)}</a>
                    <div class="small text-muted">${escapeHtml(f.veteran_code)}</div>
                </td>
                <td>${escapeHtml(f.relationship)}</td>
                <td>
                    <div>${escapeHtml(f.mobile)}</div>
                    <small class="text-muted">${escapeHtml(f.email || "-")}</small>
                </td>
                <td><span class="badge ${f.is_primary ? "bg-success" : "bg-secondary"}">${f.is_primary ? "Primary" : "Secondary"}</span></td>
                <td>
                    <button class="btn btn-sm btn-outline-danger" onclick="deleteFamilyContact(${f.id}, '${escapeHtml(f.full_name)}')">
                        <i class="fa-solid fa-trash"></i>
                    </button>
                </td>
            </tr>
        `).join("");
    } catch (e) {}
}

function openAddFamilyModal() {
    if (veteransCache.length === 0) {
        showToast("Please register a veteran first before adding family contacts.", "warning");
        return;
    }
    syncVeteranSelectors();
    new window.bootstrap.Modal(document.getElementById("addFamilyModal")).show();
}

document.getElementById("addFamilyModalForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const payload = {
        veteran_id: parseInt(document.getElementById("modalFamVetId").value, 10),
        full_name: document.getElementById("modalFamName").value.trim(),
        relationship: document.getElementById("modalFamRel").value.trim(),
        mobile: document.getElementById("modalFamMobile").value.trim(),
        email: document.getElementById("modalFamEmail").value.trim(),
        is_primary: document.getElementById("modalFamPriority").value === "true"
    };

    const resp = await VridhaAuth.apiFetch("/family", {
        method: "POST",
        body: JSON.stringify(payload)
    });
    const data = await resp.json().catch(() => ({}));
    if (resp.ok) {
        window.bootstrap.Modal.getInstance(document.getElementById("addFamilyModal"))?.hide();
        document.getElementById("addFamilyModalForm").reset();
        showToast("Family contact added!", "success");
        await Promise.all([loadFamilyTable(), refreshAllDashboardData()]);
    } else {
        showToast(data.detail || "Could not add family contact.", "danger");
    }
});

async function deleteFamilyContact(id, name) {
    const ok = await confirmDialog("Remove Family Contact", `Remove ${name} from family contacts?`);
    if (!ok) return;
    const resp = await VridhaAuth.apiFetch(`/family/delete?id=${id}`, { method: "DELETE" });
    if (resp.ok) {
        showToast("Family contact removed.", "success");
        await Promise.all([loadFamilyTable(), refreshAllDashboardData()]);
    } else {
        showToast("Failed to remove family contact.", "danger");
    }
}

// ============================================================================
// Google Maps Section (Preserving Google Maps + Geolocation + Markers)
// ============================================================================
async function initOrRefreshGoogleMapSection() {
    try {
        const resp = await VridhaAuth.apiFetch("/locations");
        if (resp.ok) {
            const data = await resp.json();
            locationsCache = data.locations || [];
            document.getElementById("mapStatusSubtitle").textContent =
                `${data.total_veterans} veteran(s) • ${data.with_coordinates} with GPS coordinates`;
        }
    } catch (e) {}

    renderMapSideList();

    const container = document.getElementById("googleMapContainer");
    const notice = document.getElementById("googleMapConfigNotice");

    if (!publicConfig.google_maps_configured || !publicConfig.google_maps_api_key) {
        container.innerHTML = `
            <div class="h-100 d-flex flex-column align-items-center justify-content-center p-4 text-center">
                <div class="rounded-circle bg-warning-subtle text-warning d-flex align-items-center justify-content-center mb-3" style="width:68px;height:68px;">
                    <i class="fa-solid fa-map-location-dot fa-2x"></i>
                </div>
                <h5 class="fw-bold mb-2">Google Maps API Key Not Configured</h5>
                <p class="text-muted small mb-3" style="max-width: 520px;">
                    VridhaMitra uses the <strong>Google Maps JavaScript API</strong> to plot registered veterans, support geolocation, and display location details. No API key was found in <code>.env</code>.
                </p>
                <div class="text-start bg-white border rounded-3 p-3 small shadow-sm" style="max-width: 520px;">
                    <div class="fw-bold mb-1">How to enable Google Maps:</div>
                    <ol class="mb-0 ps-3">
                        <li>Create a Google Maps JavaScript API key in Google Cloud Console.</li>
                        <li>Open <code>.env</code> in the project root and set:<br><code>GOOGLE_MAPS_API_KEY=YOUR_KEY_HERE</code></li>
                        <li>Restart <code>vridhamitra_server</code> and refresh this page.</li>
                    </ol>
                </div>
            </div>
        `;
        notice.className = "alert alert-info small mt-3 mb-0";
        notice.innerHTML = '<i class="fa-solid fa-circle-info me-1"></i> See <code>GOOGLE_MAPS_SETUP.md</code> for step-by-step instructions. Existing saved addresses and coordinates remain accessible in the Location Directory on the right.';
        return;
    }

    notice.className = "d-none";

    if (googleMapsScriptLoaded && window.google && window.google.maps) {
        renderGoogleMapMarkers();
        return;
    }

    if (!googleMapsLoading) {
        googleMapsLoading = true;
        window.onGoogleMapsReady = () => {
            googleMapsScriptLoaded = true;
            googleMapsLoading = false;
            initializeGoogleMapInstance();
            renderGoogleMapMarkers();
        };
        const script = document.createElement("script");
        script.src = `https://maps.googleapis.com/maps/api/js?key=${encodeURIComponent(publicConfig.google_maps_api_key)}&callback=onGoogleMapsReady`;
        script.async = true;
        script.defer = true;
        script.onerror = () => {
            googleMapsLoading = false;
            container.innerHTML = '<div class="p-4 text-center text-danger">Failed to load Google Maps JavaScript API. Check your API key and internet connection.</div>';
        };
        document.head.appendChild(script);
    }
}

function initializeGoogleMapInstance() {
    const container = document.getElementById("googleMapContainer");
    if (!container || !window.google || !window.google.maps) return;
    gMap = new window.google.maps.Map(container, {
        center: {
            lat: Number(publicConfig.map_default_lat) || 20.0059,
            lng: Number(publicConfig.map_default_lng) || 73.7602
        },
        zoom: Number(publicConfig.map_default_zoom) || 12,
        mapTypeControl: true,
        streetViewControl: false,
        fullscreenControl: true
    });
    gInfoWindow = new window.google.maps.InfoWindow();
}

function renderGoogleMapMarkers() {
    if (!gMap || !window.google || !window.google.maps) return;
    gMarkers.forEach((m) => m.setMap(null));
    gMarkers = [];

    const bounds = new window.google.maps.LatLngBounds();
    let count = 0;

    locationsCache.forEach((loc) => {
        if (!loc.has_coordinates || loc.latitude === null || loc.longitude === null) return;
        const pos = { lat: Number(loc.latitude), lng: Number(loc.longitude) };
        const marker = new window.google.maps.Marker({
            position: pos,
            map: gMap,
            title: `${loc.full_name} (${loc.veteran_code})`
        });
        marker._veteranId = loc.veteran_id;

        marker.addListener("click", () => {
            const html = `
                <div style="min-width:210px;font-family:Poppins,sans-serif;">
                    <div style="font-weight:700;font-size:15px;">${escapeHtml(loc.full_name)}</div>
                    <div style="font-size:12px;color:#64748b;">${escapeHtml(loc.veteran_code)} • Blood: <strong style="color:#dc2626;">${escapeHtml(loc.blood_group)}</strong></div>
                    <hr style="margin:6px 0;">
                    <div style="font-size:12px;">${escapeHtml(loc.address)}, ${escapeHtml(loc.city)}, ${escapeHtml(loc.state)}</div>
                    <div style="font-size:12px;margin-top:4px;"><strong>Family:</strong> ${escapeHtml(loc.primary_contact_name || "None")} ${escapeHtml(loc.primary_contact_mobile || "")}</div>
                    <div style="margin-top:8px;"><a href="veteran_profile.html?id=${loc.veteran_id}" style="font-size:12px;font-weight:600;">Open Full Profile &rarr;</a></div>
                </div>
            `;
            gInfoWindow.setContent(html);
            gInfoWindow.open(gMap, marker);
        });

        gMarkers.push(marker);
        bounds.extend(pos);
        count++;
    });

    if (count > 1) {
        gMap.fitBounds(bounds);
    } else if (count === 1) {
        gMap.setCenter(gMarkers[0].getPosition());
        gMap.setZoom(15);
    }
}

function focusMapOnVeteran(vetIdOverride) {
    const vid = vetIdOverride || parseInt(document.getElementById("mapVeteranSelect")?.value || "0", 10);
    if (!vid) return;
    const loc = locationsCache.find((l) => l.veteran_id === vid);
    if (!loc) return;
    if (!loc.has_coordinates) {
        showToast(`${loc.full_name} does not have GPS coordinates saved yet. Edit their profile to add coordinates.`, "warning");
        return;
    }
    if (gMap) {
        const pos = { lat: Number(loc.latitude), lng: Number(loc.longitude) };
        gMap.panTo(pos);
        gMap.setZoom(16);
        const marker = gMarkers.find((m) => m._veteranId === vid);
        if (marker && window.google) {
            window.google.maps.event.trigger(marker, "click");
        }
    } else {
        showToast(`Saved coordinates for ${loc.full_name}: ${loc.latitude}, ${loc.longitude} (configure Google Maps API key to view map).`, "info");
    }
}

function fitAllMapMarkers() {
    if (!gMap || gMarkers.length === 0 || !window.google) return;
    const bounds = new window.google.maps.LatLngBounds();
    gMarkers.forEach((m) => bounds.extend(m.getPosition()));
    gMap.fitBounds(bounds);
}

function centerMapOnMyLocation() {
    if (!navigator.geolocation) {
        showToast("Geolocation is not supported by this browser.", "warning");
        return;
    }
    navigator.geolocation.getCurrentPosition(
        (pos) => {
            if (gMap) {
                const p = { lat: pos.coords.latitude, lng: pos.coords.longitude };
                gMap.panTo(p);
                gMap.setZoom(15);
            }
            showToast(`Current GPS: ${pos.coords.latitude.toFixed(5)}, ${pos.coords.longitude.toFixed(5)}`, "success");
        },
        (err) => showToast("Geolocation denied or unavailable: " + err.message, "warning"),
        { timeout: 6000 }
    );
}

function renderMapSideList() {
    const q = (document.getElementById("mapLocationSearch")?.value || "").trim().toLowerCase();
    const listEl = document.getElementById("mapLocationList");
    if (!listEl) return;

    const filtered = locationsCache.filter((l) => {
        if (!q) return true;
        return (l.full_name + " " + l.veteran_code + " " + l.city + " " + l.state + " " + l.address).toLowerCase().includes(q);
    });

    if (filtered.length === 0) {
        listEl.innerHTML = '<div class="text-muted small text-center py-4">No veteran locations match your filter.</div>';
        return;
    }

    listEl.innerHTML = filtered.map((l) => `
        <div class="border rounded-3 p-2 mb-2 bg-light">
            <div class="d-flex justify-content-between align-items-start">
                <div>
                    <div class="fw-semibold small">${escapeHtml(l.full_name)} <span class="badge bg-primary-subtle text-primary">${escapeHtml(l.veteran_code)}</span></div>
                    <div class="small text-muted">${escapeHtml(l.city || "-")}, ${escapeHtml(l.state || "-")} ${escapeHtml(l.postal_code || "")}</div>
                </div>
                ${l.has_coordinates
                    ? `<button class="btn btn-sm btn-outline-primary py-0 px-2" onclick="focusMapOnVeteran(${l.veteran_id})">Focus</button>`
                    : `<button class="btn btn-sm btn-outline-warning py-0 px-2" onclick="openEditVeteranModal(${l.veteran_id})">+ GPS</button>`
                }
            </div>
            <div class="mt-1" style="font-size:11.5px;color:#475569;">
                ${l.has_coordinates ? `GPS: ${Number(l.latitude).toFixed(4)}, ${Number(l.longitude).toFixed(4)}` : "Missing coordinates (address saved)"}
            </div>
        </div>
    `).join("");
}

// ============================================================================
// Admin Profile, Settings, Diagnostics & Emergency History
// ============================================================================
async function loadAdminSection() {
    try {
        const [admResp, setResp, emResp] = await Promise.all([
            VridhaAuth.apiFetch("/admin/profile"),
            VridhaAuth.apiFetch("/settings"),
            VridhaAuth.apiFetch("/emergency/history")
        ]);

        if (admResp.ok) {
            const data = await admResp.json();
            const adm = data.admin || {};
            document.getElementById("admEmailReadonly").value = adm.email || adm.username || "";
            document.getElementById("admFullName").value = adm.full_name || "";
            document.getElementById("admMobile").value = adm.mobile || "";
            document.getElementById("admDesignation").value = adm.designation || "";
        }

        if (setResp.ok) {
            const st = await setResp.json();
            document.getElementById("setAppName").value = st.app_name || "";
            document.getElementById("setOrgName").value = st.organization_name || "";
            document.getElementById("setCity").value = st.default_city || "";
            document.getElementById("setState").value = st.default_state || "";
            document.getElementById("setMapLat").value = st.map_default_lat ?? 20.0059;
            document.getElementById("setMapLng").value = st.map_default_lng ?? 73.7602;
            document.getElementById("setMapZoom").value = st.map_default_zoom ?? 12;
        }

        if (emResp.ok) {
            const em = await emResp.json();
            const evs = em.events || [];
            const box = document.getElementById("adminEmergencyHistoryBox");
            if (evs.length === 0) {
                box.innerHTML = '<div class="vm-empty-state" style="min-height:150px;"><i class="fa-solid fa-folder-open mb-2 opacity-50"></i><div class="small fw-semibold">No Emergency Records Found</div><small>Emergency alerts and notifications will be enabled in upcoming updates.</small></div>';
            } else {
                box.innerHTML = `
                    <div class="table-responsive"><table class="table table-sm mb-0">
                        <thead><tr><th>#</th><th>Veteran</th><th>Category</th><th>Status</th><th>Time</th></tr></thead>
                        <tbody>${evs.map((r) => `<tr><td>#${r.event_id}</td><td>${escapeHtml(r.veteran_name)}</td><td>${escapeHtml(r.category)}</td><td><span class="badge bg-secondary">${escapeHtml(r.status)}</span></td><td class="small">${escapeHtml(r.timestamp)}</td></tr>`).join("")}</tbody>
                    </table></div>
                `;
            }
        }
    } catch (e) {}
}

document.getElementById("adminProfileForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const payload = {
        full_name: document.getElementById("admFullName").value.trim(),
        mobile: document.getElementById("admMobile").value.trim(),
        designation: document.getElementById("admDesignation").value.trim(),
        new_password: document.getElementById("admNewPass").value
    };
    const resp = await VridhaAuth.apiFetch("/admin/profile", {
        method: "PUT",
        body: JSON.stringify(payload)
    });
    const data = await resp.json().catch(() => ({}));
    if (resp.ok) {
        document.getElementById("admNewPass").value = "";
        showToast("Admin profile updated!", "success");
        document.getElementById("sidebarUserName").textContent = data.admin?.full_name || payload.full_name;
    } else {
        showToast(data.detail || "Could not update admin profile.", "danger");
    }
});

document.getElementById("appSettingsForm")?.addEventListener("submit", async (e) => {
    e.preventDefault();
    const payload = {
        app_name: document.getElementById("setAppName").value.trim(),
        organization_name: document.getElementById("setOrgName").value.trim(),
        default_city: document.getElementById("setCity").value.trim(),
        default_state: document.getElementById("setState").value.trim(),
        map_default_lat: parseFloat(document.getElementById("setMapLat").value),
        map_default_lng: parseFloat(document.getElementById("setMapLng").value),
        map_default_zoom: parseInt(document.getElementById("setMapZoom").value, 10)
    };
    const resp = await VridhaAuth.apiFetch("/settings", {
        method: "PUT",
        body: JSON.stringify(payload)
    });
    if (resp.ok) {
        showToast("Application settings saved!", "success");
    } else {
        showToast("Failed to save settings.", "danger");
    }
});

// ============================================================================
// Emergency Profile Link & QR Code Management (PC IPv4 + PUBLIC_BASE_URL)
// ============================================================================
let regEmergencyContext = {
    veteran_id: 0,
    veteran_code: "",
    full_name: "",
    blood_group: "",
    emergency_url: "",
    status: ""
};

let modalQrContext = {
    veteran_id: 0,
    veteran_code: "",
    full_name: "",
    blood_group: "",
    emergency_url: "",
    status: ""
};

function getRegPanelElements() {
    return {
        statusBadge: document.getElementById("regLinkStatusBadge"),
        ipInput: document.getElementById("regPcIpInput"),
        ipError: document.getElementById("regIpErrorMsg"),
        urlInput: document.getElementById("regEmergencyUrlInput"),
        openLink: document.getElementById("regOpenEmergencyLink"),
        qrBox: document.getElementById("regQrPreviewBox")
    };
}

function getModalPanelElements() {
    return {
        statusBadge: document.getElementById("modalQrStatusBadge"),
        ipInput: document.getElementById("modalPcIpInput"),
        ipError: document.getElementById("modalIpErrorMsg"),
        urlInput: document.getElementById("modalQrUrlInput"),
        openLink: document.getElementById("modalQrOpenBtn"),
        qrBox: document.getElementById("modalQrBox")
    };
}

function renderEmergencyAccessPanel(link, elements) {
    const isRevoked = link && link.status === "revoked";
    const hasUrl = Boolean(link && link.status === "active" && link.emergency_url);

    elements.statusBadge.textContent = (link?.status || "unassigned").toUpperCase();
    elements.statusBadge.className = `badge ${hasUrl ? "bg-success" : isRevoked ? "bg-danger" : "bg-warning text-dark"}`;

    if (elements.ipInput) {
        const prefill = link?.pc_ip || link?.suggested_pc_ip || "";
        if (prefill && !elements.ipInput.value) {
            elements.ipInput.value = prefill;
        }
    }
    if (elements.ipError) {
        elements.ipError.classList.add("d-none");
        elements.ipError.textContent = "";
    }

    elements.urlInput.value = hasUrl
        ? link.emergency_url
        : isRevoked
            ? "Link revoked — click Regenerate Link to activate"
            : "";
    elements.openLink.href = hasUrl ? link.emergency_url : "#";
    elements.openLink.classList.toggle("disabled", !hasUrl);

    if (hasUrl) {
        VridhaQr.renderInto(elements.qrBox, link.emergency_url, 210);
    } else if (isRevoked) {
        elements.qrBox.innerHTML = '<span class="text-danger small fw-semibold">Emergency link is revoked.</span>';
    } else {
        elements.qrBox.innerHTML = '<div class="p-3 bg-light border rounded-3 text-muted small">Enter your <strong>PC IP Address</strong> and click <strong>Generate QR Code</strong> to preview and download.</div>';
    }
}

async function generateQrWithIp(ctx, elements) {
    if (!ctx.veteran_id) return;
    const pcIp = elements.ipInput ? elements.ipInput.value.trim() : "";
    if (elements.ipError) {
        elements.ipError.classList.add("d-none");
        elements.ipError.textContent = "";
    }

    const resp = await VridhaAuth.apiFetch(`/veterans/${ctx.veteran_id}/generate-qr`, {
        method: "POST",
        body: JSON.stringify({ pc_ip: pcIp })
    });
    const data = await resp.json().catch(() => ({}));
    if (!resp.ok) {
        if (elements.ipError) {
            elements.ipError.textContent = data.detail || "Invalid PC IP Address.";
            elements.ipError.classList.remove("d-none");
        }
        showToast(data.detail || "Please enter a valid PC IP Address.", "warning");
        return;
    }

    ctx.emergency_url = data.emergency_url || "";
    ctx.status = data.status || "active";
    renderEmergencyAccessPanel(data, elements);
    showToast("Emergency URL & QR code generated!", "success");
}

async function regenerateLinkForContext(ctx, elements) {
    if (!ctx.veteran_id) return;
    const ok = await confirmDialog(
        "Regenerate Emergency Link",
        "Regenerating will immediately revoke the previous emergency link and QR code. Continue?"
    );
    if (!ok) return;

    const pcIp = elements.ipInput ? elements.ipInput.value.trim() : "";
    const resp = await VridhaAuth.apiFetch(`/veterans/${ctx.veteran_id}/regenerate-emergency-link`, {
        method: "POST",
        body: JSON.stringify({ pc_ip: pcIp })
    });
    const data = await resp.json().catch(() => ({}));
    if (resp.ok) {
        ctx.emergency_url = data.emergency_url || "";
        ctx.status = data.status || "active";
        renderEmergencyAccessPanel(data, elements);
        showToast("New emergency link generated! Previous link revoked.", "success");
    } else {
        showToast(data.detail || "Failed to regenerate link.", "danger");
    }
}

async function revokeLinkForContext(ctx, elements) {
    if (!ctx.veteran_id) return;
    const ok = await confirmDialog(
        "Revoke Emergency Link",
        "Revoking disables this QR code immediately so scanning it shows a Revoked notice. Continue?"
    );
    if (!ok) return;

    const resp = await VridhaAuth.apiFetch(`/veterans/${ctx.veteran_id}/revoke-emergency-link`, {
        method: "POST",
        body: JSON.stringify({})
    });
    const data = await resp.json().catch(() => ({}));
    if (resp.ok) {
        ctx.emergency_url = "";
        ctx.status = "revoked";
        renderEmergencyAccessPanel(data, elements);
        showToast("Emergency link revoked.", "warning");
    } else {
        showToast(data.detail || "Failed to revoke link.", "danger");
    }
}

function displayPostRegEmergencyCard(vet, link) {
    regEmergencyContext = {
        veteran_id: vet.id,
        veteran_code: vet.veteran_code,
        full_name: vet.full_name,
        blood_group: vet.blood_group,
        emergency_url: link.emergency_url || "",
        status: link.status || "active"
    };

    const card = document.getElementById("regEmergencyAccessCard");
    if (!card) return;
    card.classList.remove("d-none");
    document.getElementById("regResultVetName").textContent = vet.full_name || "-";
    document.getElementById("regResultVetCode").textContent = vet.veteran_code || "-";
    document.getElementById("regViewProfileBtn").href = `veteran_profile.html?id=${vet.id}`;

    const els = getRegPanelElements();
    if (els.ipInput) els.ipInput.value = link.pc_ip || link.suggested_pc_ip || "";
    renderEmergencyAccessPanel(link, els);
    card.scrollIntoView({ behavior: "smooth", block: "nearest" });
}

function generateRegQrWithIp() { generateQrWithIp(regEmergencyContext, getRegPanelElements()); }
function copyRegEmergencyUrl() { VridhaQr.copyUrl(regEmergencyContext.emergency_url); }
function downloadRegQrPng() { VridhaQr.downloadPng(document.getElementById("regQrPreviewBox"), regEmergencyContext.veteran_code); }
function printRegQrCard() { VridhaQr.printIdCard(document.getElementById("regQrPreviewBox"), regEmergencyContext); }
function regenerateRegEmergencyLink() { regenerateLinkForContext(regEmergencyContext, getRegPanelElements()); }
function revokeRegEmergencyLink() { revokeLinkForContext(regEmergencyContext, getRegPanelElements()); }

async function openQrManagerModal(veteranId) {
    const vet = veteransCache.find((v) => v.id === veteranId) || { id: veteranId, veteran_code: `ID #${veteranId}`, full_name: "Veteran", blood_group: "" };
    const resp = await VridhaAuth.apiFetch(`/veterans/${veteranId}/emergency-link`);
    const link = await resp.json().catch(() => ({}));
    if (!resp.ok) {
        showToast(link.detail || "Could not load emergency link.", "danger");
        return;
    }

    modalQrContext = {
        veteran_id: veteranId,
        veteran_code: vet.veteran_code || link.veteran_code,
        full_name: vet.full_name || "Veteran",
        blood_group: vet.blood_group || "",
        emergency_url: link.emergency_url || "",
        status: link.status || "unassigned"
    };

    document.getElementById("modalQrVetName").textContent = modalQrContext.full_name;
    document.getElementById("modalQrVetCode").textContent = modalQrContext.veteran_code;
    const els = getModalPanelElements();
    if (els.ipInput) els.ipInput.value = link.pc_ip || link.suggested_pc_ip || "";
    renderEmergencyAccessPanel(link, els);

    new window.bootstrap.Modal(document.getElementById("qrManagerModal")).show();
}

function generateModalQrWithIp() { generateQrWithIp(modalQrContext, getModalPanelElements()); }
function modalRegenerateQr() { regenerateLinkForContext(modalQrContext, getModalPanelElements()); }
function modalRevokeQr() { revokeLinkForContext(modalQrContext, getModalPanelElements()); }
