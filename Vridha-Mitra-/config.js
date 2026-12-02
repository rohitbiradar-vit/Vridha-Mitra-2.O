// ==========================================
// VRIDHAMITRA GLOBAL CONFIGURATION
// ==========================================

// Point this to your C++ backend server port (defaults to port 8080 on current host)
const API_BASE_URL = (window.location.protocol.startsWith("http") && window.location.hostname)
    ? `${window.location.protocol}//${window.location.hostname}:8080/api`
    : "http://localhost:8080/api";

// Helper function to check login state
function getSessionUser() {
    const userStr = localStorage.getItem("vridhamitra_user");
    return userStr ? JSON.parse(userStr) : null;
}

// Helper function to enforce role-based access
function enforceRoleAccess(allowedRole) {
    const user = getSessionUser();
    if (!user) {
        window.location.href = "login.html";
        return null;
    }
    if (user.role !== allowedRole) {
        alert("Unauthorized access. Redirecting to your dashboard.");
        // Route to correct dashboard based on role
        if (user.role === 'family') window.location.href = "dashboard.html";
        if (user.role === 'volunteer') window.location.href = "volunteer-dashboard.html";
        if (user.role === 'hospital') window.location.href = "hospital-dashboard.html";
        return null;
    }
    return user;
}