// ============================================================================
// VridhaMitra Phase 2 — Shared QR Code Rendering, PNG Export & Print Helper
// ============================================================================

const VridhaQr = (() => {
    function renderInto(containerEl, emergencyUrl, size = 210) {
        if (!containerEl) return;
        containerEl.innerHTML = "";
        if (!emergencyUrl) {
            containerEl.innerHTML = '<span class="text-muted small">No active emergency link. Generate or regenerate to create a QR code.</span>';
            return;
        }
        if (typeof window.QRCode !== "function") {
            containerEl.innerHTML = `<div class="p-3 bg-white border rounded small">QR renderer unavailable offline.<br><code>${escapeHtml(emergencyUrl)}</code></div>`;
            return;
        }

        const wrapper = document.createElement("div");
        wrapper.className = "d-inline-block bg-white p-3 rounded-3 border shadow-sm";
        containerEl.appendChild(wrapper);

        new window.QRCode(wrapper, {
            text: emergencyUrl,
            width: size,
            height: size,
            colorDark: "#000000",
            colorLight: "#ffffff",
            correctLevel: window.QRCode.CorrectLevel.M
        });
    }

    // Exports a crisp high-DPI PNG with explicit 24px white quiet zone for reliable printed camera scanning
    function buildPaddedPngDataUrl(containerEl) {
        if (!containerEl) return "";
        const srcCanvas = containerEl.querySelector("canvas");
        const srcImg = containerEl.querySelector("img");
        const pad = 24;

        if (srcCanvas) {
            const out = document.createElement("canvas");
            out.width = srcCanvas.width + pad * 2;
            out.height = srcCanvas.height + pad * 2;
            const ctx = out.getContext("2d");
            ctx.fillStyle = "#ffffff";
            ctx.fillRect(0, 0, out.width, out.height);
            ctx.drawImage(srcCanvas, pad, pad);
            return out.toDataURL("image/png");
        }
        if (srcImg && srcImg.src) {
            return srcImg.src;
        }
        return "";
    }

    function downloadPng(containerEl, veteranCode) {
        const dataUrl = buildPaddedPngDataUrl(containerEl);
        if (!dataUrl) {
            showToast("Generate an active QR code first.", "warning");
            return;
        }
        const safeCode = (veteranCode || "veteran").replace(/[^a-z0-9_-]+/gi, "-").toLowerCase();
        const a = document.createElement("a");
        a.href = dataUrl;
        a.download = `vridhamitra-emergency-qr-${safeCode}.png`;
        a.click();
    }

    function printIdCard(containerEl, info) {
        const imgSrc = buildPaddedPngDataUrl(containerEl);
        if (!imgSrc) {
            showToast("Generate an active QR code first.", "warning");
            return;
        }
        const win = window.open("", "_blank", "width=540,height=720");
        if (!win) {
            showToast("Please allow pop-ups to open the print-friendly ID card.", "warning");
            return;
        }
        win.document.write(`
            <!DOCTYPE html>
            <html>
            <head>
                <title>VridhaMitra Emergency ID Card - ${escapeHtml(info.veteran_code || "")}</title>
                <style>
                    body { font-family: Arial, sans-serif; background: #fff; color: #0f172a; margin: 0; padding: 28px; display: flex; justify-content: center; }
                    .id-card { border: 3px solid #0f2942; border-radius: 18px; width: 380px; overflow: hidden; box-shadow: 0 4px 16px rgba(0,0,0,0.08); }
                    .id-head { background: #0f2942; color: #fff; padding: 16px 20px; text-align: center; }
                    .id-head h2 { margin: 0; font-size: 20px; letter-spacing: 0.4px; }
                    .id-head small { color: #fbbf24; font-weight: 700; text-transform: uppercase; letter-spacing: 1px; }
                    .id-body { padding: 22px; text-align: center; }
                    .vet-name { font-size: 20px; font-weight: 700; margin: 4px 0; }
                    .vet-meta { font-size: 13px; color: #475569; margin-bottom: 14px; }
                    .qr-img { width: 230px; height: 230px; border: 2px solid #e2e8f0; border-radius: 10px; padding: 6px; background: #fff; }
                    .id-foot { background: #fef2f2; border-top: 2px solid #fecaca; padding: 12px 18px; text-align: center; font-size: 12px; color: #991b1b; font-weight: 700; }
                    .url-note { font-size: 10px; color: #64748b; word-break: break-all; margin-top: 10px; }
                    @media print { body { padding: 0; } .id-card { box-shadow: none; } }
                </style>
            </head>
            <body>
                <div class="id-card">
                    <div class="id-head">
                        <small>Emergency Medical ID</small>
                        <h2>VridhaMitra</h2>
                    </div>
                    <div class="id-body">
                        <div class="vet-name">${escapeHtml(info.full_name || "Veteran")}</div>
                        <div class="vet-meta">ID: <strong>${escapeHtml(info.veteran_code || "-")}</strong>${info.blood_group ? " • Blood: <strong>" + escapeHtml(info.blood_group) + "</strong>" : ""}</div>
                        <img class="qr-img" src="${imgSrc}" alt="Emergency QR Code" />
                        <div class="url-note">${escapeHtml(info.emergency_url || "")}</div>
                    </div>
                    <div class="id-foot">
                        SCAN IN EMERGENCY TO VIEW MEDICAL PROFILE &amp; FAMILY CONTACTS
                    </div>
                </div>
                <script>window.onload = function() { setTimeout(function() { window.print(); }, 250); };<\/script>
            </body>
            </html>
        `);
        win.document.close();
    }

    async function copyUrl(url) {
        if (!url) {
            showToast("No active emergency URL to copy.", "warning");
            return;
        }
        try {
            await navigator.clipboard.writeText(url);
            showToast("Emergency URL copied to clipboard!", "success");
        } catch (e) {
            showToast("Copy failed. Please copy the URL manually from the input box.", "warning");
        }
    }

    return { renderInto, downloadPng, printIdCard, copyUrl };
})();
