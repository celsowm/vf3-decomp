# M0 baseline: audited native registry

Evidence date: 2026-11-23. Branch revision at plan creation: `8519b15`.
Plan: `docs/re/native_completion_plan.md`. Machine-readable ledger:
`docs/native_ledger.json` (CSV view: `docs/native_ledger.csv`). Test run:
`docs/native_ledger_results.json`.

## Commands (reproducible)

```
python tools/native_coverage_inventory.py
python tools/native_ledger.py
$t = @(python -c "import re,pathlib;c=pathlib.Path('CMakeLists.txt').read_text(encoding='utf-8');[print(m.group(1)) for m in re.finditer(r'add_executable\((\w+)\s+tests/([\w/.-]*native[\w/.-]*\.c)',c)]")
ninja -C build @t
python tools/native_ledger_results.py
```

## Reconciliation

| Item | Result |
|---|---|
| Registry rows | 226 |
| Unique guest addresses | 224 |
| Duplicate addresses | `0x0c042d7c` (`div_signed`, `mod_s32`), `0x0c068fe4` (`quad_node`, `terrain_quad_test`) |
| Rows with a native definition | 171 (170 unique addresses + the duplicate `div_signed` row) |
| Unmatched unique addresses | 54 — exactly the plan's A–E lists (7 / 13 / 14 / 11 / 9) |
| Plan rows parsed from the document | 54, all reconciled by address and name |

The duplicate rows are dispatcher dead code: `vf3_readable_find` returns the
first match.  `terrain_quad_test` is therefore reported as an unmatched row
in the CSV, but it is not an additional unmatched *address*.

## Re-audit of the existing matches

Every evidence field is independent in the ledger:

| Field | Rows | Meaning |
|---|---|---|
| `mapped` | 171/226 | a definition exists in `vf3nativeview`/`vf3nativegame` |
| `differential_tested` | 171/226 | a test source calls the native symbol and the readable entry |
| `mutation_tested` | 171/226 | a mutation list targets lines of the definition (or its grouped helpers) |
| `runtime_call_site` | 47/226 | a runtime source calls the symbol; linkage alone is not integration |
| `capture_tested` | 19/226 | an original `.cases` corpus exists for the entry |
| `contract_reviewed` | 170/226 | mapped + differential + mutation + a written RE note |

All 147 distinct differential executables cited by mapped rows were rebuilt
from the current tree and executed: **147 pass, 0 fail, 0 missing, 0 timeouts**.
This is a re-run of the current sources, not a claim that the originally
recorded mutation gates were re-executed.

Mutation results in the ledger are labelled `reported_only`: 170 rows cite a
passing `N/N caught` figure in a `docs/re/native_*.md` note, but the gates have
not all been re-run in this baseline.  `axis_angle_matrix` (`0x0c03c750`) has a
definition, a differential test and a mutation list but **no RE note**; it is
the one mapped row without `contract_reviewed`.

None of the 19 oracle tests replays the *native* symbol directly: they route
the readable port over the captured corpus.  The capture field therefore
records an oracle leg for the **entry**, not a native replay; the chain
native == readable == generated == oracle is not closed at the native leg by
any existing test.

## Aliases reviewed

The seven reviewed aliases and their rationale are recorded in
`tools/native_ledger.py` and in each ledger row.  The only address-level
subtlety is `div_signed` / `mod_s32`: both registry rows name the same signed
remainder body at `0x0c042d7c`, so the correct native symbol is
`vf3_native_mod_s32`, not `vf3_native_div_s32`.

## Known unresolved evidence

- `vtable_trampoline` (`0x0c035cba`): the readable port does not match the
  retained translation (r14 restore and literal-pool/global address); no
  native credit is allowed before this is resolved.
- 170 rows have no runtime call site; being compiled into a static library is
  not evidence that the SDL3 host reaches them.
- 207 rows have no oracle leg for the entry, and 171 mapped rows have none
  that replays the native implementation.
- The 54 unmatched addresses are still **unmatched**, not proven absent: the
  automated name/address scan found no native definition carrying any of them.
  Per-entry source/caller/callee/capsule triage is tracked in the ledger's
  `plan_group`, `plan_work` and `limitations` fields and is the work of §4.

## Milestone status

M0 (audited baseline) is met for the registry mapping.  M1–M4 remain open:
this audit does not add native implementations, does not re-run every mutation
gate, and does not demonstrate scenario-level integration.
