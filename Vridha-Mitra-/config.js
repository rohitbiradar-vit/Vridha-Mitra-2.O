// ============================================================================
// VRIDHAMITRA PHASE 1 — GLOBAL CONFIGURATION & ADMIN SESSION MANAGER
// ============================================================================

const SERVER_ORIGIN = (window.location.protocol.startsWith("http") && window.location.hostname)
    ? `${window.location.protocol}//${window.location.hostname}:${window.location.port || "8080"}`
    : "http://localhost:8080";

const API_BASE_URL = (window.location.protocol.startsWith("http") && window.location.hostname)
    ? `${window.location.protocol}//${window.location.hostname}:${window.location.port || "8080"}/api`
    : "http://localhost:8080/api";

const VridhaAuth = (() => {
    const KEY_ACCESS = "vridha_access_token";
    const KEY_USER = "vridha_admin_user";

    function getAccessToken() {
        return localStorage.getItem(KEY_ACCESS) || "";
    }

    function getUser() {
        try {
            const raw = localStorage.getItem(KEY_USER);
            return raw ? JSON.parse(raw) : null;
        } catch (e) {
            return null;
        }
    }

    function saveSession(authPayload) {
        if (authPayload.access_token) {
            localStorage.setItem(KEY_ACCESS, authPayload.access_token);
        }
        if (authPayload.user) {
            localStorage.setItem(KEY_USER, JSON.stringify(authPayload.user));
        }
    }

    function clearSession() {
        localStorage.removeItem(KEY_ACCESS);
        localStorage.removeItem(KEY_USER);
        localStorage.removeItem("vridha_refresh_token");
        localStorage.removeItem("vridha_user");
    }

    function isLoggedIn() {
        return Boolean(getAccessToken());
    }

    async function apiFetch(endpoint, options = {}) {
        const url = endpoint.startsWith("http") ? endpoint : `${API_BASE_URL}${endpoint}`;
        const headers = Object.assign({}, options.headers || {});
        if (!headers["Content-Type"] && options.body && typeof options.body === "string") {
            headers["Content-Type"] = "application/json";
        }
        const token = getAccessToken();
        if (token) {
            headers["Authorization"] = `Bearer ${token}`;
        }

        const response = await fetch(url, Object.assign({}, options, { headers }));
        if (response.status === 401 && !options.skipAuthRedirect) {
            clearSession();
            if (!window.location.pathname.endsWith("login.html")) {
                window.location.href = "login.html?expired=1";
            }
        }
        return response;
    }

    async function ensureAuthenticated() {
        const token = getAccessToken();
        if (!token) {
            clearSession();
            window.location.href = "login.html";
            return null;
        }

        try {
            const meResp = await apiFetch("/auth/me");
            if (!meResp.ok) {
                clearSession();
                window.location.href = "login.html";
                return null;
            }
            const freshUser = await meResp.json();
            localStorage.setItem(KEY_USER, JSON.stringify(freshUser));
            return freshUser;
        } catch (e) {
            const cached = getUser();
            if (cached) return cached;
            window.location.href = "login.html";
            return null;
        }
    }

    async function logout() {
        const token = getAccessToken();
        try {
            await fetch(`${API_BASE_URL}/auth/logout`, {
                method: "POST",
                headers: Object.assign(
                    { "Content-Type": "application/json" },
                    token ? { Authorization: `Bearer ${token}` } : {}
                ),
                body: JSON.stringify({})
            });
        } catch (e) {
            // Ignore offline errors during logout cleanup
        }
        clearSession();
        window.location.href = "login.html";
    }

    return {
        getAccessToken,
        getUser,
        saveSession,
        clearSession,
        isLoggedIn,
        apiFetch,
        ensureAuthenticated,
        logout
    };
})();

function escapeHtml(str) {
    if (str === null || str === undefined) return "";
    return String(str)
        .replace(/&/g, "&amp;")
        .replace(/</g, "&lt;")
        .replace(/>/g, "&gt;")
        .replace(/"/g, "&quot;")
        .replace(/'/g, "&#39;");
}

function showToast(message, variant = "info") {
    let container = document.getElementById("vridhaToastContainer");
    if (!container) {
        container = document.createElement("div");
        container.id = "vridhaToastContainer";
        container.className = "toast-container position-fixed bottom-0 end-0 p-3";
        container.style.zIndex = "1150";
        document.body.appendChild(container);
    }

    const bgMap = {
        success: "text-bg-success",
        danger: "text-bg-danger",
        warning: "text-bg-warning",
        info: "text-bg-dark"
    };
    const toastEl = document.createElement("div");
    toastEl.className = `toast align-items-center ${bgMap[variant] || "text-bg-dark"} border-0 shadow-lg`;
    toastEl.setAttribute("role", "alert");
    toastEl.innerHTML = `
        <div class="d-flex">
            <div class="toast-body fw-medium">${escapeHtml(message)}</div>
            <button type="button" class="btn-close ${variant === "warning" ? "" : "btn-close-white"} me-2 m-auto" data-bs-dismiss="toast"></button>
        </div>
    `;
    container.appendChild(toastEl);

    if (window.bootstrap && window.bootstrap.Toast) {
        const t = new window.bootstrap.Toast(toastEl, { delay: 4200 });
        toastEl.addEventListener("hidden.bs.toast", () => toastEl.remove());
        t.show();
    } else {
        setTimeout(() => toastEl.remove(), 4200);
    }
}
