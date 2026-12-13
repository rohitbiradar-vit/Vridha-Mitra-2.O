# VridhaMitra — B.Tech Viva Questions & Answers

### 1. Why did you migrate the backend from Python (FastAPI) to C++?
C++ provides native OS socket handling, deterministic memory management, zero interpreter overhead, and direct integration of custom Data Structures (Linked List, Queue, Stack, Tree, Graph) and Algorithms (Merge Sort, Binary Search) inside the live request pipeline.

### 2. Why did you use a Singly Linked List (`EmergencyHistoryList`) for emergency history?
Emergency events for a veteran are appended chronologically and vary in count. A Singly Linked List with `head_` and `tail_` pointers supports $O(1)$ insertion without contiguous memory reallocation, and $O(n)$ sequential traversal/search.

### 3. How does your Notification Queue avoid losing pending jobs if the server crashes or restarts?
Every SOS notification job is first inserted into the MySQL `notification_jobs` table (`status = 'pending'`) inside the same database transaction as the `sos_logs` row, and then enqueued into the in-memory FIFO `NotificationJobQueue`. On server startup, `NotificationWorker::loadPendingFromDatabase()` reloads any pending/retryable rows back into the queue.

### 4. Why is a Stack used for administrative actions, and why can't Undo delete an SOS alert?
Administrative metadata changes (like assigning a caretaker or toggling NFC status) follow LIFO undo order using `AdminActionStack`. Emergency audit events (`sos_acknowledge`, `sos_resolve`) are marked `reversible = false` so `POST /api/admin/actions/undo` refuses to undo or conceal safety incident records.

### 5. Explain how your Tree and Graph structures differ in this project.
- **HierarchyTree** models strict parent-child containment (`India -> State -> District -> City -> Area` and `Emergency Taxonomy -> Category -> Subcategory`), traversed via Preorder, Inorder, and Postorder.
- **CareNetworkGraph** models many-to-many relationships (`Veteran <-> Caretaker <-> Area <-> Care Hubs / Hospitals`), traversed via BFS, DFS, and Dijkstra's shortest-path algorithm over configured hop weights.

### 6. Why did you choose Merge Sort instead of Bubble Sort or Quicksort?
Merge Sort guarantees $O(n \log n)$ time complexity in all cases (best, average, and worst) and is a **stable** sort—meaning events with equal severity retain their timestamp ordering.

### 7. When is Binary Search valid in your project, and what is its complexity?
Binary Search requires sorted data. In `GET /api/veterans/search`, we first sort the veteran list by `user_id` or `email` using Merge Sort ($O(n \log n)$) and then run `binarySearchVeteranById` / `binarySearchVeteranByEmail` in $O(\log n)$ time, returning the exact comparison count.

### 8. How do you ensure a veteran's QR code is secure and doesn't leak Aadhaar or passwords?
The QR code contains only an unguessable 256-bit CSPRNG URL-safe token (`/emergency/identify/<TOKEN>`). MySQL stores its `SHA-256` hash (`qr_token_hash`) for lookup, and the public `/api/emergency/identify/<TOKEN>` endpoint is rate-limited (`429`) and returns only minimum emergency fields (name, age, blood group, medical conditions, allergies, emergency contact, caretaker name).

### 9. How do you prevent duplicate NFC tags from identifying the wrong veteran?
`veteran_identifications.nfc_tag_uid` has a `UNIQUE` database constraint, and `assignNfcTag()` explicitly checks for any other veteran with the same active UID inside a transaction, returning `409 Conflict` if already assigned.

### 10. How are user passwords and sessions secured?
Passwords are salted and hashed with **PBKDF2-HMAC-SHA256** (15,000 iterations) before storage. Login issues a short-lived HMAC-SHA256 signed access token (15 min) plus a 7-day rotating refresh token stored as a `SHA-256` hash in `user_sessions`, allowing persistent login across browser restarts and immediate revocation on logout.
