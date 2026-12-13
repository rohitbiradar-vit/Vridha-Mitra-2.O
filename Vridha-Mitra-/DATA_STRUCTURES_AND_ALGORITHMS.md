# Data Structures and Algorithms in VridhaMitra

This document explains every C++ Data Structure and Algorithm implemented in the backend, its exact file and class/function location, why it was chosen, its time complexity, and a concrete example from the application.

---

## 1. Singly Linked List — `EmergencyHistoryList`
- **Files**: `backend/include/dsa/linked_list.hpp`, `backend/src/dsa/linked_list.cpp`
- **Used in**: `GET /api/emergency/history` in `backend/include/api_routes.hpp`
- **Why it is used**: Emergency incidents for a veteran arrive sequentially over time and vary dynamically in count. A Singly Linked List with `head_` and `tail_` pointers allows $O(1)$ insertion at the beginning (`insertAtHead`) or end (`insertAtTail`) without array reallocation.
- **Operations Performed**:
  - `insertAtHead(rec)` / `insertAtTail(rec)` — $O(1)$
  - `searchByEventId(eventId)` / `searchByStatus(status)` — $O(n)$
  - `removeByEventId(eventId)` — $O(n)$ (used only for in-memory list filtering; never deletes persisted audit logs)
  - `toVector()` — $O(n)$
- **Example**: Veteran A triggers SOS events `#10` (resolved), `#20` (active). `insertAtTail` chains `#10 -> #20 -> nullptr`. `searchByStatus("active")` traverses nodes and returns `[#20]`.

---

## 2. FIFO Queue — `NotificationJobQueue`
- **Files**: `backend/include/dsa/queue.hpp`, `backend/src/dsa/queue.cpp`
- **Used in**: `NotificationWorker` (`backend/include/notification_worker.hpp`), `POST /api/emergency/sos`, `POST /api/nfc/sos`, and server startup in `backend/src/main.cpp`
- **Why it is used**: Emergency notifications must be dispatched fairly in **First-In, First-Out (FIFO)** order so earlier SOS alerts are never starved. It is thread-safe (`PlatformMutex`) and backed by MySQL `notification_jobs` so pending jobs are reloaded into the queue on server restart.
- **Operations Performed**:
  - `enqueue(job)` — $O(1)$
  - `dequeue(outJob)` — $O(1)$
  - `peek(outJob)` — $O(1)$
  - `containsJobId(jobId)` / `snapshot()` — $O(n)$
- **Example**: Veteran A triggers SOS -> `job #1` (to Caretaker X) is enqueued; Veteran B triggers SOS -> `job #2` (to Caretaker Y) is enqueued. The worker dequeues `job #1` first, marks it `sent` in MySQL, then processes `job #2`. If delivery fails, `attempts` is incremented and the job is re-queued up to `max_attempts`.

---

## 3. Bounded LIFO Stack — `AdminActionStack`
- **Files**: `backend/include/dsa/stack.hpp`, `backend/src/dsa/stack.cpp`
- **Used in**: `ServerContext::action_stack` (`backend/include/api_routes.hpp`), `POST /api/caretakers/assign`, `POST /api/identification/nfc/status`, `POST /api/emergency/acknowledge`, `GET /api/dsa/actions`, `POST /api/admin/actions/undo`
- **Why it is used**: Administrative actions follow **Last-In, First-Out (LIFO)** order when reviewing recent changes or undoing the most recent reversible administrative change (e.g., caretaker assignment or NFC deactivation). Non-reversible emergency audit records (`sos_acknowledge`, `sos_resolve`) have `reversible = false`, so undo safely refuses to alter or conceal SOS history.
- **Operations Performed**:
  - `push(entry)` — $O(1)$ amortized (drops oldest if at capacity 50)
  - `pop(outEntry)` — $O(1)$
  - `peek(outEntry)` — $O(1)$
  - `recentEntries()` — $O(n)$
- **Example**: Admin assigns Caretaker Y to Veteran A by mistake -> pushed onto `action_stack`. Admin clicks **Undo** -> `pop()` reverts Veteran A back to Caretaker X.

---

## 4. General N-ary Tree — `HierarchyTree`
- **Files**: `backend/include/dsa/tree.hpp`, `backend/src/dsa/tree.cpp`
- **Used in**: `GET /api/dsa/tree` in `backend/include/api_routes.hpp`
- **Why it is used**: Geographic jurisdictions (`India -> State -> District -> City -> Area`) and emergency categories (`Emergency Taxonomy -> Category -> Subcategory`) are naturally hierarchical. A tree stores parent-child containment cleanly and aggregates veteran counts at every level.
- **Operations Performed**:
  - `insertPath(labels, types, leafIncrement)` — $O(h \cdot d)$ where $h$ is tree height and $d$ is sibling branching factor
  - `findNode(label)` — $O(N)$
  - `preorderTraversal()`, `inorderTraversal()`, `postorderTraversal()` — $O(N)$
- **Example**: Inserting `Maharashtra -> Pune -> Pune -> Camp` and `Maharashtra -> Pune -> Pune -> Kothrud` creates `Pune (count=2)` with children `Camp (1)` and `Kothrud (1)`. Preorder visits parent regions before local areas; postorder aggregates leaf counts upward.

---

## 5. Weighted Adjacency-List Graph — `CareNetworkGraph`
- **Files**: `backend/include/dsa/graph.hpp`, `backend/src/dsa/graph.cpp`
- **Used in**: `GET /api/dsa/graph` in `backend/include/api_routes.hpp`
- **Why it is used**: Relationships between veterans, caretakers, residential areas, command hubs, and hospitals form a many-to-many network rather than a strict hierarchy.
- **Algorithms & Time Complexities**:
  - **BFS (`bfs`)**: $O(V + E)$ — explores level-by-level from a node to discover directly connected caretakers and nearby care hubs.
  - **DFS (`dfs`)**: $O(V + E)$ — explores connected care paths recursively.
  - **Dijkstra's Shortest Path (`dijkstraShortestPath`)**: $O((V + E) \log V)$ using a min-priority queue — finds the minimum nominal hop-weight path between configured area/hub nodes (note: models configured network hop weights, not live GPS road routes).
- **Example**: Edges `Area:Camp --(1.8)--> Hospital:RubyHall`, `Area:Camp --(2.2)--> Hub:CommandCenter`, `Area:Shivajinagar --(1.5)--> Hub:CommandCenter`. Dijkstra finds the shortest path from `Area:Camp` to `Hospital:Sahyadri` via `Hub:CommandCenter` -> `Area:Shivajinagar`.

---

## 6. Sorting Algorithm — Merge Sort
- **Files**: `backend/include/dsa/algorithms.hpp`, `backend/src/dsa/algorithms.cpp`
- **Functions**: `mergeSortEmergencyEvents(...)`, `mergeSortVeterans(...)`
- **Used in**: `GET /api/emergency/history`, `GET /api/veterans`, `GET /api/veterans/search`
- **Why it is used**: Merge Sort guarantees **$O(n \log n)$ worst-case time complexity** (unlike Quicksort's $O(n^2)$ worst case) and is **stable**, preserving relative timestamp order when two emergency events share the same severity (`critical > high > medium`) or status (`active > acknowledged > resolved`).
- **Complexity**: Time $O(n \log n)$ best/average/worst; Space $O(n)$ auxiliary buffer.
- **Example**: Given `[Resolved/Medium, Active/High, Active/Critical]`, `mergeSortEmergencyEvents(..., PriorityAndTime, true)` outputs `[Active/Critical, Active/High, Resolved/Medium]`.

---

## 7. Searching Algorithm — Binary Search
- **Files**: `backend/include/dsa/algorithms.hpp`, `backend/src/dsa/algorithms.cpp`
- **Functions**: `binarySearchVeteranById(...)`, `binarySearchVeteranByEmail(...)`
- **Used in**: `GET /api/veterans/search`
- **Why it is used**: After sorting veteran records by `user_id` or `email` with Merge Sort, Binary Search locates any exact veteran record in **$O(\log n)$** time instead of $O(n)$ linear scanning, and records the exact number of comparisons performed.
- **Complexity**: Time $O(\log n)$ after $O(n \log n)$ sort; Space $O(1)$.
- **Example**: Searching ID `40` in `[10, 20, 30, 40, 50]` checks `30` (mid), goes right, checks `40` -> found in **2 comparisons**.
