// ============================================================================
// VridhaMitra Phase 1 — Admin Login & First-Time Setup Workflow
// ============================================================================

function setInlineAlert(elementId, message, type) {
    const box = document.getElementById(elementId);
    if (!box) return;
    if (!message) {
        box.className = "alert d-none";
        box.textContent = "";
        return;
    }
    box.className = `alert alert-${type} shadow-sm small`;
    box.textContent = message;
}

(function initLoginPage() {
    const loginForm = document.getElementById("loginForm");
    const setupForm = document.getElementById("adminSetupForm");
    if (!loginForm) return;

    const params = new URLSearchParams(window.location.search);
    if (params.get("expired") === "1") {
        setInlineAlert("authAlert", "Your session expired. Please sign in again.", "warning");
    }

    // Redirect immediately if already authenticated
    (async () => {
        if (typeof VridhaAuth !== "undefined" && VridhaAuth.isLoggedIn()) {
            const resp = await VridhaAuth.apiFetch("/auth/me", { skipAuthRedirect: true }).catch(() => null);
            if (resp && resp.ok) {
                window.location.href = "dashboard.html";
                return;
            }
            VridhaAuth.clearSession();
        }

        // Check if admin.txt needs initial administrator setup
        try {
            const stResp = await fetch(`${API_BASE_URL}/auth/setup-status`);
            if (stResp.ok) {
                const st = await stResp.json();
                if (st.needs_setup && setupForm) {
                    loginForm.classList.add("d-none");
                    setupForm.classList.remove("d-none");
                    document.getElementById("authHeading").textContent = "Initial Admin Setup";
                }
            }
        } catch (e) {
            setInlineAlert("authAlert", "Cannot reach the VridhaMitra server. Please ensure the server is running.", "warning");
        }
    })();

    // Standard Admin Login
    loginForm.addEventListener("submit", async (e) => {
        e.preventDefault();
        setInlineAlert("authAlert", "", "info");

        const user = document.getElementById("loginUser").value.trim();
        const pass = document.getElementById("loginPass").value;
        const btn = loginForm.querySelector('button[type="submit"]');
        const orig = btn.innerHTML;
        btn.disabled = true;
        btn.innerHTML = '<span class="spinner-border spinner-border-sm me-2"></span>Signing In...';

        try {
            const resp = await fetch(`${API_BASE_URL}/login`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({ username: user, password: pass })
            });
            const data = await resp.json().catch(() => ({}));
            if (resp.ok && data.access_token) {
                VridhaAuth.saveSession(data);
                window.location.href = "dashboard.html";
            } else {
                setInlineAlert("authAlert", data.detail || "Invalid admin credentials.", "danger");
            }
        } catch (err) {
            setInlineAlert("authAlert", "Network error. Start vridhamitra_server and try again.", "danger");
        } finally {
            btn.disabled = false;
            btn.innerHTML = orig;
        }
    });

    // First-Time Setup
    if (setupForm) {
        setupForm.addEventListener("submit", async (e) => {
            e.preventDefault();
            setInlineAlert("authAlert", "", "info");

            const payload = {
                full_name: document.getElementById("setupFullName").value.trim(),
                email: document.getElementById("setupEmail").value.trim(),
                username: document.getElementById("setupEmail").value.trim(),
                mobile: document.getElementById("setupMobile").value.trim(),
                designation: document.getElementById("setupDesignation").value.trim(),
                password: document.getElementById("setupPassword").value
            };

            const btn = setupForm.querySelector('button[type="submit"]');
            const orig = btn.innerHTML;
            btn.disabled = true;
            btn.innerHTML = '<span class="spinner-border spinner-border-sm me-2"></span>Creating Admin...';

            try {
                const resp = await fetch(`${API_BASE_URL}/auth/setup`, {
                    method: "POST",
                    headers: { "Content-Type": "application/json" },
                    body: JSON.stringify(payload)
                });
                const data = await resp.json().catch(() => ({}));
                if (!resp.ok) {
                    setInlineAlert("authAlert", data.detail || "Setup failed.", "danger");
                } else {
                    setInlineAlert("authAlert", "Initial Admin created securely! Please sign in now.", "success");
                    setupForm.classList.add("d-none");
                    loginForm.classList.remove("d-none");
                    document.getElementById("authHeading").textContent = "Admin Sign In";
                    document.getElementById("loginUser").value = payload.email;
                }
            } catch (err) {
                setInlineAlert("authAlert", "Network error reaching backend.", "danger");
            } finally {
                btn.disabled = false;
                btn.innerHTML = orig;
            }
        });
    }

    const toggleBtn = document.getElementById("togglePassword");
    const passInput = document.getElementById("loginPass");
    if (toggleBtn && passInput) {
        toggleBtn.addEventListener("click", () => {
            const isPass = passInput.type === "password";
            passInput.type = isPass ? "text" : "password";
            toggleBtn.innerHTML = isPass ? '<i class="fa-solid fa-eye-slash"></i>' : '<i class="fa-solid fa-eye"></i>';
        });
    }
})();
