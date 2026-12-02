const regForm = document.getElementById("registerForm");
if (regForm) {
    regForm.addEventListener("submit", async (e) => {
        e.preventDefault();
        
        const payload = {
            first_name: document.getElementById("regFirst").value,
            last_name: document.getElementById("regLast").value,
            username: document.getElementById("regUser").value,
            mobile: document.getElementById("mobile").value,
            password: document.getElementById("regPass").value,
            role: "veteran", 
            age: document.getElementById("age").value || null,
            gender: document.getElementById("gender").value || null,
            blood_group: document.getElementById("bloodGroup").value || null,
            emergency_contact: document.getElementById("emergencyContact").value || null,
            aadhaar: document.getElementById("aadhaar").value || null
        };

        const registerBtn = document.getElementById("registerBtn");
        registerBtn.innerHTML = "Creating...";
        registerBtn.disabled = true;

        try {
            const response = await fetch(`${API_BASE_URL}/register`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify(payload)
            });
            
            if (!response.ok) {
                alert("Database Error! Email might already exist.");
            } else {
                alert("Account created successfully!");
                window.location.href = "login.html";
            }
        } catch (error) {
            alert("Network Error.");
        } finally {
            registerBtn.innerHTML = "Create Account";
            registerBtn.disabled = false;
        }
    });
}

const logForm = document.getElementById("loginForm");
if (logForm) {
    logForm.addEventListener("submit", async (e) => {
        e.preventDefault();
        const user = document.getElementById("loginUser").value;
        const pass = document.getElementById("loginPass").value;

        try {
            const response = await fetch(`${API_BASE_URL}/login`, {
                method: "POST",
                headers: { "Content-Type": "application/json" },
                body: JSON.stringify({ username: user, password: pass })
            });
            const data = await response.json();
            
            if (response.ok) {
                localStorage.setItem("userEmail", user);
                localStorage.setItem("userRole", data.role);
                localStorage.setItem("userMobile", data.mobile);
                localStorage.setItem("userFirstName", data.first_name); 
                window.location.href = "dashboard.html"; 
            } else {
                alert("Login Failed: Invalid credentials");
            }
        } catch (error) {
            alert("Network Error. Is the C++ backend server running?");
        }
    });
}

const togglePassword = document.getElementById("togglePassword");
const loginPass = document.getElementById("loginPass");
if (togglePassword && loginPass) {
    togglePassword.addEventListener("click", () => {
        const type = loginPass.type === "password" ? "text" : "password";
        loginPass.type = type;
        togglePassword.innerHTML = type === "password" ? '<i class="fa-solid fa-eye"></i>' : '<i class="fa-solid fa-eye-slash"></i>';
    });
}