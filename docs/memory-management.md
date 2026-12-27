# Engine ↔ script memory management

FIFE exposes C++ to Python via **SWIG** (`%module(directors="1")`, generated
`_fife_swig`, proxy `fife.py`). This document is the **ownership contract**:
for every object crossing the boundary, who allocates, who owns/destroys, what
happens on transfer, and what happens on destruction. It is the written
counterpart to the SWIG annotations and is enforced by
`swig -Wall` + `tools/memory_check/lint_swig_ownership.py` + regression tests.

The original analysis pointed at a now-dead wiki page; see the SWIG reference:
*SWIG/Python → Memory management*, `www.swig.org/Doc4.4/Python.html`).

---

## 1. The four values of ownership

Every C++ object reachable from Python has exactly one ownership class:

| Class | Meaning | `thisown` | Destroyed by |
|---|---|---|---|
| **engine-owned** | created & retained by the engine; script has a non-owning proxy | `False` | engine (`~Engine`/`~Layer`/`~Map`/`~Model`/explicit `deleteInstance`…) |
| **script-owned** | constructed in Python; not yet handed to engine | `True` | Python GC (`__swig_destroy__`/`delete_X`) |
| **adopted / transferred** | script-created but ownership moved to engine on a call | `True`→**`False`** (SWIG `DISOWN`) | engine; caller must NOT delete |
| **non-owning observer** | borrowed ref/listener; no lifetime guarantee | `False` | not destroyed by proxy; lifetime via `FifeClass::lifetimeToken` |
| **shared** | `std::shared_ptr` in C++ (`IPather` token, etc.) | n/a | last owner |
| **weak** | `std::weak_ptr<void>` `lifetimeToken()`; `__swig_invalidated` | n/a | check `expired()` before use |

**Default policy.** If SWIG can't prove ownership it sets `thisown=false`.
*Engine-created → non-owning proxy. Script-created → owning proxy.* Ownership
**transfer** is **explicit**, never guessed.

### SWIG mechanics used

- `thisown` (Python) ↔ `SWIG_POINTER_OWN`; `thisown=0/1`.
- **`%newobject`** — **only** for functions returning a *freshly `new`-ed*
  pointer/value. **Never** on `&`, `const &`, or member returns. A past
  `%newobject getDisplay;` on `Display const&` (member `m_display`) emitted
  `SWIG_POINTER_OWN` and caused a double-free; this is now guarded by the lint.
- **`DISOWN`** typemap (`%apply SWIGTYPE *DISOWN { ... };`) on **adopting**
  parameters → clears `thisown`.
- **`__disown__()`** for **directors** (script-implemented C++): reverses
  ownership; C++ then `shared_ptr`/holds + `__del__` pairs with director.
- **`SWIG_POINTER_DISOWN`** in generated wrappers ↔ `DISOWN`.
- **`thisown` is a property reading `x.this.own()`;** invalidated proxies keep
  it readable via a sentinel. *(Set `thisown` before clearing `this`.)*

### C++ mechanics used

- **RAII**; `std::unique_ptr` owning members (e.g. `Model::m_*`,
  `Layer::m_instances`, `adoptPather(unique_ptr<IPather>)`,
  `adoptCellGrid(unique_ptr<CellGrid>)`, `Model` ctor adopting renderers).
- **`std::shared_ptr` / `std::weak_ptr`**; `FifeClass::lifetimeToken()`.
- **No raw owning `new`/`delete`** across boundary; prefer value/`&`/`const&`;
  non-owning raw `T*` only, documented.
- **`FifeClass::getId()`** stable id; `__eq__/__hash__`.

---

## 2. Ownership matrix (current FIFE)

### `FifeClass` base (`src/fife/util/base/fifeclass.h`)
| API | Ownership |
|---|---|
| `FifeClass()` / `getId()` | `fifeid_t` id; not ownership |
| `~FifeClass()` | resets `m_lifetimeToken` → **`lifetimeToken().expired()==true`** |
| `std::weak_ptr<void> lifetimeToken() const` | weak; check `expired()` before non-owning use; **C++-only** (not SWIG) |
| `bool isValid() const` | alive (`m_lifetimeToken != nullptr`); SWIG; see `fife_is_valid` |

### `Instance` (`src/fife/model/structures/instance.{h,i}`, `layer.*`)
| API | Ownership |
|---|---|
| `fife.Instance(...)` Python ctor | **script-owned** (`thisown=1`) until handed over; C++ doc says normally created via `addInstance` |
| `Layer::createInstance(...)` → `Instance*` | **engine-owned**; non-owning proxy (`thisown=0`); `unique_ptr` then `release()` into `m_instances` |
| `Layer::addInstance(Instance*, ...)` | **adopts** raw `Instance*`; `%apply ...DISOWN{...instance}` → `thisown=0`; `~Layer`/`deleteInstance` destroy; caller must NOT delete |
| `Layer::adoptInstance(Instance*, ...)` (`%extend`, alias) | same as `addInstance`, explicit name; `DISOWN` |
| `Layer::removeInstance(Instance*)` | **non-owning** removal; NO delete; fires `onInstanceDelete`; C++ symmetric `source->removeInstance` + `target->addInstance`; **Python shim restores `thisown=1`**; `%pythoncode Layer_removeInstance_py` |
| `Layer::deleteInstance(Instance*)` | **remove + destroy**; `Instance::~Instance` fires `InstanceDeleteListener::onInstanceDeleted` + `onInstanceDelete`; **proxy invalidation** (`__swig_invalidated`, `thisown=0`, `this`→`_SWIG_INVALIDATED_THIS`, raises on use); `%pythoncode Layer_deleteInstance_py` |
| `Instance::addDeleteListener(InstanceDeleteListener*)` / `removeDeleteListener` | **non-owning**; `__disown__` for script directors; listener notified `onInstanceDeleted` in `~Instance` |
| `Instance::getLocation()/...`, `getInstance(...)`, `getInstances()` | non-owning refs/vectors; lifetime = engine-owned instance/layer |

### `Layer` / `Map` / `Model` (`layer.*`, `map.*`, `model.*`)
| API | Ownership |
|---|---|
| `Map::createLayer(...)`, `Model::createMap(...)`, `Model::createCellGrid(...)`, `Layer::createCellCache()` | **engine-owned**; non-owning proxy |
| `Map::createLayer` grid (`CellGrid*`) | `Layer::setCellGrid`... `CellGrid` engine-owned / adopted; `Model::adoptCellGrid(unique_ptr)` |
| `Layer::addChangeListener/removeChangeListener`, `Map`, `Model` listeners | **non-owning**; `__disown__` directors |
| `Model::adoptPather(unique_ptr<IPather>)` / SWIG `adoptPatherOwned` + `%pythoncode Model_adoptPather` (explicit disown/ownership transfer) | **adopts** `IPather*`; `m_pathers` `unique_ptr`; `%ignore` raw `Model::adoptPather` |
| `Model::adoptCellGrid(unique_ptr<CellGrid>)` | **adopts**; `m_adoptedGrids`; `%ignore` raw |
| `Model(RenderBackend*, vector<unique_ptr<RendererBase>>)` (`%extend`) | **adopts** renderers |
| `Map::addInstanceForTransfer` / `removeInstanceForTransfer` | internal cross-layer transfer; non-owning; `Map::update` `removeInstance`+`addInstance` |

### `Action` (`action.h`, `action.i`, `actionaudio`)
| API | Ownership |
|---|---|
| `Action::adoptVisual(IVisual*)` | **adopts**; `m_visual`; `~Action delete m_visual`; **`DISOWN`**; `getVisual<T>()` non-owning |
| `Action::adoptAudio(ActionAudio*)` | **adopts**; `m_audio`; `~Action delete m_audio`; **`DISOWN`**; `getAudio()` non-owning |
| `m_lifetimeToken` | uses inherited `FifeClass::m_lifetimeToken` + `lifetimeToken()`; `Instance::m_actionLifetime` checks `!expired()` |

### `IPather` / `RoutePather` (`ipather.*`, `routepather.*`)
| API | Ownership |
|---|---|
| `IPather : public FifeClass` | inherits `lifetimeToken`, `getId` |
| `lifetimeToken()` | `std::weak_ptr<void>`; `Instance::ActionInfo::m_patherLifetime` checks `!expired()` before `m_pather->cancelSession`; `m_pather` **non-owning** |
| `Object::setPather(IPather*)` | **non-owning**; object doesn't own pather; either caller keeps alive OR `Model::adoptPather`; `test_pather_lifecycle` |
| `IPather::createRoute(...) -> Route*` | **engine/pather-owned** `Route` (`Route : public FifeClass`); `solveRoute/followRoute(Route*,...)` non-owning |
| `%feature("director") IPather` | script can subclass; `__disown__`; exceptions unrolled `handleDirectorException` |

### `Window` / `Display` (`window.*`, `display.*`)
| API | Ownership |
|---|---|
| `Window::getDisplay() -> Display const&` | **non-owning member ref** `Display m_display`; `Display` **stateless/static-only**; `thisown=0`; **NO `%newobject`** |
| `Window::getSettings() -> WindowSettings const&` | non-owning member ref; `thisown=0` |
| `Display::*` | `static`, no instance state |

### Directors (`LayerChangeListener`, `InstanceDeleteListener`, `InstanceChangeListener`, `InstanceActionListener`, `IPather`, `LayerChangeListener`, trigger/event listeners, …)
| API | Ownership |
|---|---|
| proxy + C++ director pair | **proxy owns C++ director by default**; `__disown__()` reverses (C++ `shared_ptr`/increfs Python; must destroy together); `handleDirectorException`; `__disown__` for script subclasses added to engine |
| callback args (`Layer*`, `Instance*`, `Instance*&`, `std::vector<Instance*>&`, ...) | **non-owning**, valid only during call; don't retain; don't delete |
| `onInstanceCreate` / `onInstanceDelete` / `onInstanceDeleted` | notification only; no ownership transfer; `onInstanceDeleted` ⇒ object is dying |

### `FifeClass` `thisown`/invalidation
| Field | Meaning |
|---|---|
| `thisown` | Python proxy owns C++; `False`=engine/non-owning |
| `__swig_destroy__` | `delete_X`; called by `__del__` iff `thisown` |
| `__swig_invalidated` | set by `fife_invalidate_proxy`; read with `getattr`; `fife.fife_is_valid(obj)` |
| `this` sentinel `_SWIG_INVALIDATED_THIS` | after invalidation `thisown` still readable; SWIG can't convert → raises; `__del__` safe |
| `fife.fife_invalidate_proxy(obj)` / `fife.fife_is_valid(obj)` | shared invalidation + Python validity check (`utilbase.i`) |
| `_fife_swig` | low-level module; shims call generated `_fife_swig.X` explicitly |

---

## 3. Rules (MUST)

1. **One owner.** Exactly one side destroys. `thisown` MUST match reality.
2. **`%newobject` ONLY** for newly-allocated returns; **never** `&`/`const&`/member. 
3. **Adopting calls are explicit + `DISOWN`.** `addInstance`/`adoptInstance`,
   `adoptPather`, `adoptCellGrid`, renderer adoption. No `DISOWN`-less adoption.
4. **Non-owning removal is symmetric.** `removeInstance` restores ownership;
   `deleteInstance` destroys + invalidates.
5. **Engine-created ⇒ engine-owned + non-owning proxy.** Scripts don't `delete`
   engine objects; `thisown=0`.
6. **Reduce raw pointers.** value / `T&` / `const T&` where no polymorphic
   transfer; `std::unique_ptr` ownership; `nullptr`→`std::optional`; no raw
   owning `new`/`delete`; no returning refs to temporaries/members unless
   non-owning + `thisown=0`.
7. **Lifetime safety.** `FifeClass::lifetimeToken()` / `expired()` before
   non-owning use; `InstanceDeleteListener`; `__swig_invalidated`; invalidated
   proxy raises. `removeInstance` ≠ `deleteInstance`.
8. **Directors.** `__disown__`, paired destruction, `handleDirectorException`,
   no engine→script after teardown, no stashing callback args.
9. **`swig -Wall`** clean + **`lint_swig_ownership.py`** clean; `-Werror` on
   project sources (`COMPILE_WARNING_AS_ERROR`; generated wrappers `-w`).
10. **Prefer engine-created factories + handles** over script `new` + hand-off;
    `FifeClass::getId`/handle; keep allocation + ownership on one side.
11. **`%apply` ownership annotations scoped**; verify generated
    `SWIG_POINTER_OWN`/`SWIG_POINTER_DISOWN`; no `SWIGTYPE*` without destructor;
    no SWIG "memory leak" warnings.
12. **`thisown` discipline in `%pythoncode`.** Set `thisown` before clearing
    `this`; restore `thisown` on non-owning removal; don't read `thisown` on an
    invalidated proxy without `getattr`.
13. **`-dirvtable`** note: SWIG historically warns per-object director vtables
    can leak; verify with ASan/LSan + long-soak. `-fastproxy/-fastdispatch` OK.

---

## 4. What is NOT covered / known gaps

- **Proxy invalidation is applied to `Layer::deleteInstance`**; **not
  yet** `~Layer`, `Map::deleteMap`, `Model::deleteMap`, raw `~Instance`,
  `removeLayer`, `destroyCellCache`, `ImageManager::invalidate`, etc.
- **`FifeClass::lifetimeToken` is C++-only**; no `isValid()`; Python relies on
  `__swig_invalidated`. `IPather::lifetimeToken` originally separate; now
  inherited.
- **`%apply` scope:** name-scoped `FIFE::Instance *instance` currently also
  matches e.g. `_wrap_LayerChangeListener_onInstanceCreate`; verified harmless
  (C++→Python `SwigDirector` uses `SWIG_NewPointerObj(...,0)`); **not maximally
  scoped**. `%clear`/`%rename` scoped forms didn't take in full build.
- **Still many raw `T*`** across API; **no `std::shared_ptr` SWIG typemaps**;
  `unique_ptr` not exposed; API reduction ongoing. 
- **C++ `Layer::addInstance`** raw `Instance*` (rename not done); SWIG exposes
  `adoptInstance` alias + `DISOWN`. **`IPather`** raw in C++ + `unique_ptr`
  `adoptPather`. 
- **C++ `~Layer`** deletes `m_instances`; `removeInstance` transfers out;
  `addInstance` adopts; `deleteInstance` destroys + notifies. 
- **`-dirvtable`** enabled; quick churn showed no measured per-object leak
  (SWIG 4.5.1 dropped the warning); still verify under sanitizers.

---

## 5. How to verify / measure

- Build `*-dbg-asan` (`X_ENABLE_ASAN=ON`, `detect_leaks=1` LSan, `ASAN_OPTIONS`),
  `PYTHONMALLOC=debug`, `-X dev`, `SWIG_PYTHON_SILENT_MEMLEAK` **off**.
- `swig -Wall`, `cppcheck`, `clang-tidy`, `swig -python -Wall`; diff generated
  `fifePYTHON_wrap.cxx` for `SWIG_POINTER_OWN`/`SWIG_POINTER_DISOWN`.
- `tools/memory_check/lint_swig_ownership.py`.
- Regression tests: `tests/swig_tests/test_window_display_ownership.py`,
  `test_instance_ownership_lifecycle.py`, `test_instance_proxy_invalidation.py`,
  `test_pather_lifecycle.py`, `test_engine_lifecycle.py`.
- Steady-state churn (warmup + `gc.collect()`, snapshot-diff `tracemalloc`,
  `sys.getallocatedblocks`, `gc`, RSS slope ≈ 0); `thisown` inventory; 
  LSan/ASan clean; `onInstanceDeleted` ⇒ proxy invalidated; `lifetimeToken`
  expired ⇒ no use.

## 6. CI gate

`.github/workflows/memory-management.yml` builds the **ASan+LSan** preset
(`clang22-x64-linux-dbg` + `-DSANITIZE_ADDRESS=ON`, `BUILD_PYTHON_BINDINGS=ON`), stages generated
`_fife_swig.so`/`_fifechan_swig.so`/`fife.py`/`fifechan.py`, then runs:

- `tools/memory_check/lint_swig_ownership.py src/fife --strict` — no `%newobject`
  on reference/member returns, no `DISOWN`-less adopting function.
- generated-wrapper check: `_wrap_Window_getDisplay` must NOT be
  `SWIG_POINTER_OWN`.
- regression SWIG tests under `LD_PRELOAD` (clang ASan runtime),
  `ASAN_OPTIONS=detect_leaks=1`, `PYTHONMALLOC=debug`, `-X dev`, and
  `tools/memory_check/lsan.suppressions` (CPython/SDL/SWIG one-time allocations):
  `test_window_display_ownership.py`,
  `test_instance_ownership_lifecycle.py`, `test_instance_proxy_invalidation.py`,
  `test_pather_lifecycle.py`, `test_engine_lifecycle.py`.
- `python3 -X dev tools/memory_check/measure_memory.py --iterations 20000 --strict`:
  steady-state RSS **slope <= 512 kB/10k** in a plain build, overridden to
  100000 kB/10k under ASan (allocator quarantine inflates RSS; the gate then
  relies on `getallocatedblocks`, `gc`, LSan and the `thisown` inventory):
  `createInstance`/`deleteInstance`, `adoptInstance`/`removeInstance`, and
  director churn; `thisown` inventory unchanged; live `Instance` count
  unchanged; invalidated proxy raises.

**Director (`-dirvtable`) note.** The churn scenario creates/destroys
Python-owned `LayerChangeListener` directors (no `__disown__`). Calling
`__disown__` without transferring the director to a C++ owner **intentionally
leaks** by SWIG design (`thisown=False`, C++ holds a Python ref, nobody deletes
the C++ director) — it must NOT be used as a `-dirvtable` leak indicator. With
Python-owned directors the trend is flat (~5 blocks / 20k iterations; +0
`gc` objects). SWIG's old `-dirvtable` "per-object vtable never freed" warning
is checked here under ASan/LSan rather than assumed.
**Sanitizer wiring.** `CMake/presets/base.json` defines
`SANITIZE_ADDRESS`/`-THREAD`/`-UNDEFINED`, but no CMake code consumed them, so
`*-asan` presets built **without** instrumentation. `CMakeLists.txt` now wires
those options into `add_compile_options`/`add_link_options` (off by default), so
the CI gate really links ASan/LSan. Two pre-existing `-Werror` build failures
had to be fixed to build the ASan preset with GCC 14/16:
`CellCache::getCellsInCircle` (`uint16_t` overflow/warning → `uint32_t`) and
`Trigger::Trigger` (`TriggerDefinition` aggregate missing-field initializers).
