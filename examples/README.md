# ota-api examples

Each subdirectory (`basic`, `platform`, …) is a **standalone ESP-IDF project**.
Dependencies are declared in that project’s **`main/idf_component.yml`** (ESP-IDF puts the
manifest on the **main** component, not next to the root `CMakeLists.txt`).

The component published to the registry is defined by **`idf_component.yml` at the repo root**;
example projects use `override_path: "../../../"` in CI so they build against the PR checkout
(checkout path must be named `ota-api`).

Create a project from the registry:

```bash
idf.py create-project-from-example "pedroluisdionisiofraga/ota-api:platform"
```