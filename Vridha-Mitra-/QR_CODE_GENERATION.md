# VridhaMitra — QR Code Generation & Printing Guide

## 1. Library & Architecture
VridhaMitra uses **`qrcodejs` (v1.0.0)** integrated in `dashboard.html` and `veteran_profile.html` alongside our shared helper **`qr_helper.js`**.

- **Payload Stored Inside QR Code:** **Only** the unique emergency URL (`<baseUrl>/emergency/<token>`). No medical details, personal emails, addresses, or sequential IDs are embedded inside the QR image.
- **Error Correction Level:** `QRCode.CorrectLevel.M` (15% recovery), balancing compact module density with reliable camera scanning even on laminated/printed cards.
- **Reusability for Future NFC Phase:** The exact same `<baseUrl>/emergency/<token>` URL will be written as an NDEF URL record onto physical NFC tags in a future phase.

---

## 2. Export & Print Readability Guarantees
1. **White Quiet Zone Padding (`VridhaQr.buildPaddedPngDataUrl`):** When exporting a PNG (`Download QR (PNG)`), `qr_helper.js` composites the QR `<canvas>` onto a larger canvas with a `24px` solid `#ffffff` margin on all four sides and high-contrast `#000000` modules. This ensures phone cameras detect the finder patterns reliably even on dark surfaces or tight ID card crops.
2. **Print-Friendly ID Card (`VridhaQr.printIdCard`):** Generates a clean, high-contrast printable medical ID card displaying:
   - VridhaMitra Emergency Medical ID header
   - Veteran Full Name, Veteran Code (`VM-0001`), and Blood Group
   - High-resolution padded QR image
   - Emergency URL fallback text and responder instructions
