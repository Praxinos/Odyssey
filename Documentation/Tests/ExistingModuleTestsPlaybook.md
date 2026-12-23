# Tests for existing modules: playbook

This document is the method used to add automation tests to the Epos modules (`Source/Epos`, `Source/EposEditor`, December 2026), with the decisions taken on the way. It is written to be given to Claude at the start of the same work on another part of the plugin (Core, Iliad, Ariane, ...), so that the session follows the same process without asking the same questions again.

It adds to the skills of the `praxinos-dev` plugin (`automation-test-quality`, `cpp-style`, `build-and-test`, `change-workflow`) and never replaces them: the skills say how one test is written and checked, this document says in which order a whole part is covered.

Reference results of Epos: 2241 tests, the lists `EposSuspectedBugs.md` and `EposTestsDeferred.md` in this folder, and the test folders `Source/EposEditor/EposTracksEditor/Private/Tests` and `Source/EposEditor/EposSequenceEditor/Private/Tests` as models of fixtures, access headers and test files.

## How to start a session

Give Claude this document and the part to cover, for example:

> Read `Documentation/Tests/ExistingModuleTestsPlaybook.md` and apply it to `Source/Iliad` and `Source/IliadEditor`. Start with the audit and the plan, and stop for my approval before step 0.

## Standing decisions

These were asked once for Epos. Apply them without asking again, unless the person says otherwise.

1. **Host module.** The tests of runtime code are hosted in an editor module: the lowest editor module which sees all the runtime modules of the part. A runtime module gets no test folder. A module with pure code and no editor dependency may host its own tests.
2. **Suspected bugs are listed and set aside.** A behavior which looks wrong at reading gets an id (`<PART>-BUG-NNN`) in `Documentation/Tests/<Part>SuspectedBugs.md` (file:line, reason, grouped by module). A test asserts only uncontested behaviors: a suspected bug is never frozen by a test. The header comment of a test file names the bug ids of the behaviors it leaves out.
3. **Scope.** Tests which need no production change, and tests which need a light exposure only. A real change of mechanic (lambda extraction, function split, injected dependency, replaceable renderer) is never done: it is listed for a later decision.
4. **Light exposure = nested class `FTest`** (rule `test-access` of the skill). One line `class FTest;` at the bottom of the production class; the definition and its wrappers in `Private/Tests/Access/{Module}TestAccess_{Owner}.h`; a cpp-only function is left untouched and reached by a wrapper defined in a test block ending its `.cpp`. When the tests of another module need the access, the owning module exports wrappers in `Public/Tests/Access/{Module}TestAccess_Exported.h`.
5. **Test kinds and order** inside a module: fixtures, Core, Undo, Assets, then the exposures pass, then Driven last. A driven test exists only when no function test can assert the behavior.
6. **Driven tests** use direct Slate event injection only (no Automation Driver), run with `-RenderOffScreen`, and skip themselves with a warning starting with `SKIPPED:` under `-nullrhi`. Widgets get ids with the `SLATEDRIVER_*` macros of `OdysseySlateDriverIds.h`. No screenshot or visual test.
7. **Fixtures.** Each host module has its own adapted copy of the fixtures in `Private/Tests/{Module}TestUtils.h` (and `UndoTestUtils`, `AssetTestUtils`, `DrivenTestUtils`). No module is created to share test code.
8. **User state.** A test never leaves a trace in the configuration of the person who runs it: settings are guarded and restored, assets go to a sandbox folder under `Saved/Automation/Tmp/{Module}Tests` emptied at the start and the end of each test, and nothing calls `SaveConfig` on a user ini.
9. **Commits.** The person commits each step themself. Claude never commits; it ends each step built, tested and ready to commit, then waits for the go-ahead of the next step.
10. **Python on Windows** is run with `py`, never `python`.

## Process

### Audit (read-only)

One reader per unit of code (about one per module or large folder). Nothing is built or run. Each behavior is classed: testable without change, with a light exposure, with a real change of mechanic, not automatable. The suspected bugs seen at reading start the bug list. The audit also gives the dependency graph of the modules (from the `Build.cs` files) and the fixtures each unit asks for.

### Plan

The plan gives: the host module of each tested module, the order of the modules (bottom-up along the dependency graph), the fixtures, the hypotheses on which most of the plan depends, and a target number of tests. The person approves it before anything is written.

### Step 0: prototypes

A few throwaway tests which prove the heaviest fixtures before the plan relies on them (for Epos: a bare Sequencer under `-nullrhi`, the real toolkit, the parent search, a level viewport client, reading a painted element list). Stop and report the results. If the main hypothesis fails, the plan is revised with the person.

### Pass 1: one host module after the other, bottom-up

For each module, in this order, each sub-step ending with a full verification and a stop for the commit:

1. **Basic tests** (Core, Undo, Assets), with no production change.
2. **Exposures pass**: the `FTest` access layer and the tests it unlocks. Each exposure refused as a real change of mechanic is listed.
3. **Driven tests**: widget ids, driven fixture, one file per family.

### Pass 2: integration

Scenarios which cross the modules (create, insert, clone, save and reload, undo across modules, export, ...), written in the top editor module, mostly of the Assets kind. They assert only the wiring between modules; the exact values stay in pass 1. A scenario blocked by something out of scope is listed, not forced.

### Final lists

- `Documentation/Tests/<Part>TestsDeferred.md`: every test not written, with an id (`<PART>-DEFER-NNN`), classed as real change of mechanic (the change needed and the number of tests it unlocks), light exposure not done, blocked by a suspected bug, other, or not automatable (the manual check).
- The two lists are kept in sync: each bug id of the bug list appears in the deferred list, on an entry or in a section of bugs which hold no test (duplicate, no test possible, already pinned by a test).

## How a sub-step is run

With multi-agent workflows when they are enabled, otherwise the same roles in sequence:

1. **Fixture agent**: writes the fixtures and a few proof tests, and is the only one which builds at this stage.
2. **Writers**: one per test file, in parallel, without building. Each returns the suspected bugs found, the exposures it would need and the tests it deferred, with the reason.
3. **Independent reviewer** per file (agent `praxinos-dev:automation-test-reviewer`), which does not receive the conclusions of the writer.
4. **Fixer** per file, which applies the review.
5. **Integrator**: one build, runs the tests (one editor process per file at first, so that a crash does not hide the other files), fixes, and checks by mutation that the tests can fail: a targeted change of the production code must make the targeted tests fail on their own assertion; the file is then restored byte for byte. A test which cannot fail is removed.
6. **Full verification** by the main session (below), then the report.

## Verification of each step

- Editor target builds with 0 warning. After any change in a runtime module or a `Build.cs`, the game target builds too.
- The tests of the part run under `-nullrhi`, twice in a row: read `Found N automation tests` and each `Test Completed`. A `SKIPPED:` line is not a success.
- The driven tests run with `-RenderOffScreen`, three times in a row.
- The tests of the other parts still pass (no regression).
- The checker `check_automation_tests.py` reports 0 violation.
- The sandbox folders are empty, no engine `ensure` in the logs, the user ini files are back to their start state, and `git status` shows only the expected files.

## Pitfalls met on Epos

- Under `-nullrhi` nothing renders: code which renders thumbnails or frames needs a guard in production, or stays out of the tests.
- A test which opens an editor, a Sequencer or a viewport can change the user ini (viewport type, show flags, Sequencer settings): guard the section and restore it.
- Two fixtures which each open an editor on the same kind of asset may not be usable in one test: prove it in step 0.
- Driven tests: a click needs a mouse move with a non-zero delta first, each drag move goes on its own tick, a sub-menu is opened by a click on its entry (not by hover), tool tips are closed before each gesture, and a test never touches a splitter or a column menu (they save the configuration).
- Tests which create assets with revision control enabled must skip with a `SKIPPED:` warning, or the run uses `-SCCProvider=None`.
- A widget created during a test and destroyed at a later tick can raise an engine `ensure` in a later test: close what the test opened, and check the logs for `ensure` even when every test passes.
- Agents which return lists of bugs or deferred tests produce duplicates between the write and the fix stages: dedupe by file and line before numbering.
- The numbers of deferred tests are estimates (one behavior per test), not tests written.
- The documents of this folder use CRLF line endings: edit them with a script in binary mode, never with `sed`.

## What stays with the person

- Approving the plan, and giving the go-ahead of each step.
- Committing.
- Deciding each suspected bug (real bug to fix, or intended behavior to assert), then asking for the pass which writes the tests waiting for it.
- Deciding which real changes of mechanic are worth their tests.
