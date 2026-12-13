# VridhaMitra — Object-Oriented Programming (OOP) Design

This project uses a clean C++14 OOP architecture designed for clarity, maintainability, and separation of concerns.

## 1. Inheritance Hierarchy

```text
                Person (Abstract Base Class)
               /             |              \
              /              |               \
         Veteran       FamilyMember         Admin
```

- **`Person` (`backend/include/person.hpp`)**:
  - `protected` attributes: `id_`, `full_name_`, `mobile_`, `email_`, `created_at_`, `updated_at_`.
  - Constructors (default + parameterized) and `virtual ~Person() = default`.
  - Pure virtual method `virtual std::string getRole() const = 0;` making `Person` an abstract base class.
  - Virtual method `virtual std::string getDisplaySummary() const;` overridden by derived classes.

- **`Veteran` (`backend/include/veteran.hpp`)**:
  - Publicly inherits from `Person`.
  - Adds `private` personal (`veteran_code_`, `date_of_birth_`, `age_`, `gender_`), medical (`blood_group_`, `allergies_`, `medical_conditions_`, `medical_instructions_`), and location (`address_`, `city_`, `state_`, `postal_code_`, `has_coordinates_`, `latitude_`, `longitude_`) fields.
  - Static helper `Veteran::formatVeteranCode(int numericId)` generates `VM-0001`, `VM-0002`, etc.

- **`FamilyMember` (`backend/include/family_member.hpp`)**:
  - Publicly inherits from `Person`.
  - Associates with a veteran via `veteran_id_` and `veteran_code_`, plus `relationship_` and `is_primary_`.

- **`Admin` (`backend/include/admin.hpp`)**:
  - Publicly inherits from `Person`.
  - Stores `username_`, PBKDF2 `password_hash_`, `designation_`, and `last_login_at_`.

---

## 2. Encapsulation & Manager Classes
Each manager class encapsulates a specific responsibility and communicates via well-defined public methods:

| Class | Files | Responsibility |
| :--- | :--- | :--- |
| `FileManager` | `file_manager.hpp/.cpp` | Low-level file I/O, serialization, escaping, atomic updates |
| `VeteranManager` | `veteran_manager.hpp/.cpp` | Veteran validation, DOB-to-age calculation, duplicate checks, CRUD, Binary Search |
| `FamilyManager` | `family_manager.hpp/.cpp` | Linked family member CRUD & veteran foreign-key validation |
| `AuthenticationManager` | `auth_manager.hpp/.cpp` | Initial admin setup, PBKDF2 login verification, Bearer token validation & sessions |
| `DashboardManager` | `dashboard_manager.hpp/.cpp` | Computes live KPIs, Chart.js datasets, activity feeds, and map markers |

---

## 3. Core OOP Concepts Demonstrated
1. **Abstraction**: `Person` defines a common contract (`getRole()`, `getDisplaySummary()`) without exposing implementation details.
2. **Inheritance**: `Veteran`, `FamilyMember`, and `Admin` reuse common identity/contact attributes and timestamps from `Person`.
3. **Encapsulation**: Member fields are `private` or `protected` with validated getters/setters (`setCoordinates`, `clearCoordinates`, etc.).
4. **Polymorphism**: Virtual `getRole()` and `getDisplaySummary()` allow uniform handling of derived objects through `Person` pointers/references.
5. **Composition & Dependency Injection**: Managers hold references to `FileManager` (`DashboardManager` composes `FileManager`, `VeteranManager`, and `FamilyManager`), avoiding global state.
