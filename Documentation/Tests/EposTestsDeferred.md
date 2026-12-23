# Epos tests: deferred tests and checks which cannot be automated

Written on 2026-12-23. About 2241 automation tests `Odyssey.Epos.*` exist under the `Private/Tests` folder of each host module (kinds Core, Undo, Assets, Driven).

Scope rule. The work done covers the tests needing no production change, and the tests needing a light exposure (a nested class FTest wrapper, an accessor, a widget Id, a header moved to Public). This document lists what was left out:

- the tests needing a real mechanic change of the production code (a lambda of a menu extracted into a function, a function opening a native dialog split, a dependency injected, a null check changing behavior, a renderer or an encoder made replaceable);
- the light exposures which were not done;
- the tests blocked only by a suspected bug (ids EPOS-BUG-NNN of EposSuspectedBugs.md; the bugs themselves are not the subject here);
- the checks which cannot be automated (visual result, native OS dialogs, real video encoding, game world);
- other deferred points: tests left to write without production change, fixtures, proof runs, user decisions, test-side residue.

Each entry has an identifier EPOS-DEFER-NNN, in document order. The entries added by the completeness check against the step documents sit at the end of the table or of the module section of their kind. So do the entries added by the check of the header comments of the test files against the bug list (tests held by a suspected bug which no entry counted).

Every bug id of EposSuspectedBugs.md (EPOS-BUG-001 to EPOS-BUG-537) appears in this document: on an entry when tests are held by it, or in the section 'Suspected bugs holding no deferred test', with the reason.

How the counts were obtained. The entries come from the step documents (EposStep15_ExposuresAndDeferred.md, EposStep16_ExposuresAndDeferred.md, EposPass2_Integration.md), from the test audit journal and from the header comments of the test files. Each item was checked against the current code, then the items needing the same production change were merged. A count is a number of behaviors, one behavior per test. When several sources gave different counts for one change, each behavior is counted once. The counts are estimates: no test was written or run for this document, and the line numbers are those read on 2026-12-23.

Notations. Paths are relative to the repository root. Sources: S15 = EposStep15_ExposuresAndDeferred.md, S16 = EposStep16_ExposuresAndDeferred.md, P2 = EposPass2_Integration.md (line numbers of these files), AUD = test audit journal, HDR = header comment of a test file. `(not verified against the code)` marks an item kept from a source without a full check.

## Summary

Entries and tests unlocked, per module and per kind. The 'not automatable' column counts manual checks and unlocks no test.

| Module | Mechanic change | Light exposure not done | Blocked by a suspected bug | Other | Not automatable | Total tests |
|---|---|---|---|---|---|---|
| EposActors | 0 entries, 0 tests | 0 entries, 0 tests | 3 entries, 10 tests | 0 entries, 0 tests | 1 checks | 10 |
| EposMovieScene | 0 entries, 0 tests | 0 entries, 0 tests | 0 entries, 0 tests | 0 entries, 0 tests | 0 checks | 0 |
| EposNote | 0 entries, 0 tests | 0 entries, 0 tests | 0 entries, 0 tests | 0 entries, 0 tests | 0 checks | 0 |
| EposSequence | 2 entries, 1 tests | 1 entries, 2 tests | 16 entries, 45 tests | 2 entries, 10 tests | 0 checks | 58 |
| EposTracks | 2 entries, 9 tests | 3 entries, 7 tests | 16 entries, 53 tests | 1 entries, 2 tests | 2 checks | 71 |
| EposPattern | 0 entries, 0 tests | 2 entries, 11 tests | 0 entries, 0 tests | 0 entries, 0 tests | 0 checks | 11 |
| EposNamingConvention | 2 entries, 6 tests | 0 entries, 0 tests | 3 entries, 15 tests | 2 entries, 4 tests | 0 checks | 25 |
| EposTracksEditor | 20 entries, 84 tests | 12 entries, 81 tests | 49 entries, 185 tests | 18 entries, 97 tests | 12 checks | 447 |
| EposSequenceEditor | 27 entries, 147 tests | 11 entries, 61 tests | 51 entries, 220 tests | 22 entries, 153 tests | 16 checks | 581 |
| Total | 53 entries, 247 tests | 29 entries, 162 tests | 138 entries, 528 tests | 45 entries, 266 tests | 31 checks | 1203 |

Bug ids: of the 537 ids of EposSuspectedBugs.md, 444 are cited on entries and 93 are listed in 'Suspected bugs holding no deferred test' (38 no test, 47 duplicates of another id, 8 pinned by an existing test, 0 fixed).

EposMovieScene and EposNote have nothing deferred: each holds one constructor beside its module class (Source/Epos/EposMovieScene/Private/EposMovieSceneSequence.cpp, Source/Epos/EposNote/Private/StoryNote.cpp), the step documents defer nothing for them, the bug list holds no bug located in them, and the only entry reading their code (EPOS-DEFER-282, the completion mode set by the constructor of the sequence) is counted for EposSequenceEditor.

A test blocked by a suspected bug inside a mechanic entry is counted in the mechanic entry. Tests writable today without any change are listed in the 'Other' kind, or named 'not counted' inside an entry.

How a deferred behavior is classed:

```mermaid
flowchart TD
    A[Behavior without test] --> B{Can a test read the result?}
    B -- "no: pixels, native dialog, real encoding, game world" --> N[Not automatable: manual check]
    B -- yes --> C{Is the expected result contested by a suspected bug?}
    C -- yes --> K[Blocked by a suspected bug: decide the bug first]
    C -- no --> D{Reachable with the production code as it is?}
    D -- "yes: fixture, proof run or decision missing" --> O[Other deferred point]
    D -- no --> E{Is a wrapper, an accessor, a widget Id or a header move enough?}
    E -- yes --> L[Light exposure not done]
    E -- no --> M[Mechanic change]
```

## Mechanic changes

Best ratio first: the 15 entries which unlock the most tests.

| Rank | Entry | Module | Change | Tests unlocked |
|---|---|---|---|---|
| 1 | EPOS-DEFER-027 | EposSequenceEditor | FEncoderSettingsDetailsCustomization: codec presets, encoder list parsing, argument cleaning | 12 |
| 2 | EPOS-DEFER-028 | EposSequenceEditor | Lighttable button, combo and menu of the Sequencer tool bar | 12 |
| 3 | EPOS-DEFER-029 | EposSequenceEditor | FImportImageSequenceConverter: structure and cell filling in one step which renders | 11 |
| 4 | EPOS-DEFER-007 | EposTracksEditor | ShotSequenceTools::UpdateChannel sets and restores the key group mode of the Sequencer | 10 |
| 5 | EPOS-DEFER-008 | EposTracksEditor | SCinematicBoardSectionThumbnails: insert lambdas of the '+' menus and lambdas of the take menu | 10 |
| 6 | EPOS-DEFER-030 | EposSequenceEditor | Entries of the 'Viewport Display Settings' menu save the settings | 10 |
| 7 | EPOS-DEFER-009 | EposTracksEditor | IsAnimationInEditionMode reads the asset editor subsystem directly | 9 |
| 8 | EPOS-DEFER-031 | EposSequenceEditor | SExportPDFSettings cannot be constructed without rendering | 8 |
| 9 | EPOS-DEFER-032 | EposSequenceEditor | SNewStoryboardSettings::OnCreateStoryboard does the level step, the creation, the opening and the window close in one function | 8 |
| 10 | EPOS-DEFER-033 | EposSequenceEditor | Void functions of the shot library called without current Sequencer | 8 |
| 11 | EPOS-DEFER-010 | EposTracksEditor | Opening of the note editor from a note section or from the note list of a board section, and of the animation editor from a timeline key | 8 |
| 12 | EPOS-DEFER-034 | EposSequenceEditor | FEposSequenceFBXInterop: code between the guard and the dialogs | 7 |
| 13 | EPOS-DEFER-035 | EposSequenceEditor | FSceneRenderer is not replaceable | 7 |
| 14 | EPOS-DEFER-036 | EposSequenceEditor | Import image sequence type of SNewStoryboardSettings | 7 |
| 15 | EPOS-DEFER-037 | EposSequenceEditor | FExportPDFExporter::Export: window size, image fit, output path | 6 |

### Recurring families of change

- Lambdas of a menu or of a widget builder extracted into member functions. The action, the CanExecute condition or the check state of an entry is a lambda local to the function which builds the menu. A test cannot call it, and the entry is often reachable only by hover. The change is the same each time: named member functions taking plain arguments, reached through the nested class FTest; the lambda only forwards. Entries: EPOS-DEFER-008, EPOS-DEFER-016, EPOS-DEFER-017, EPOS-DEFER-018, EPOS-DEFER-011, EPOS-DEFER-024, EPOS-DEFER-015, EPOS-DEFER-025, EPOS-DEFER-019, EPOS-DEFER-028, EPOS-DEFER-038, EPOS-DEFER-049, EPOS-DEFER-050, EPOS-DEFER-006.
- A save of the user configuration separated from the logic. The function does its work then calls SaveConfig (or an engine setter which saves) on the configuration of the user. The change: the save goes through one replaceable point, or is moved to the caller. Entries: EPOS-DEFER-007, EPOS-DEFER-014, EPOS-DEFER-030, EPOS-DEFER-039, EPOS-DEFER-041, EPOS-DEFER-036, EPOS-DEFER-023, EPOS-DEFER-045.
- A window, a native dialog or an asset editor opening split from the logic or injected. The logic to test sits between a guard and a modal window, a native dialog or UAssetEditorSubsystem::OpenEditorForAsset (which writes the recent assets of the user). The change: the opening step becomes a replaceable function, or the function is split. Entries: EPOS-DEFER-009, EPOS-DEFER-010, EPOS-DEFER-022, EPOS-DEFER-044, EPOS-DEFER-032, EPOS-DEFER-040, EPOS-DEFER-034, EPOS-DEFER-042, EPOS-DEFER-047, EPOS-DEFER-051, EPOS-DEFER-033.
- A renderer, an encoder or an external process made replaceable. The tests run with -nullrhi: nothing renders. The change: the render or process step is an injected function, so the data part runs alone. Entries: EPOS-DEFER-035, EPOS-DEFER-029, EPOS-DEFER-012, EPOS-DEFER-027, EPOS-DEFER-031, EPOS-DEFER-004.
- Pure computations extracted from a long function. A size, a path or a choice is computed inline in a function which renders or needs live objects. Entries: EPOS-DEFER-013, EPOS-DEFER-037, EPOS-DEFER-046, EPOS-DEFER-043, EPOS-DEFER-048, EPOS-DEFER-001, EPOS-DEFER-003, EPOS-DEFER-053, EPOS-DEFER-052.

The entries are grouped by module and ordered by tests unlocked, highest first. The area is given in each entry.

### EposSequence (2 entries, 1 tests)

#### EPOS-DEFER-001 - UMoviePipelineStoryboardBlueprintLibrary::GetNotes: frame conversion of the burn-in

- Area: EposSequenceHelpers.
- Location: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:1825-1846 (conversion :1837, lookup :1845).
- Not testable today: The conversion of the current root frame of the pipeline from the render frame rate to the tick resolution: it needs a live UMoviePipeline with job, config and render state.
- Change needed: Extract the conversion and the lookup into a function taking plain data (sequence, root frame in render rate, effective frame rate); the BlueprintPure function stays a forwarder. The null checks of EPOS-BUG-021 are a separate decision.
- Tests unlocked: 1. A root frame given in a render rate different from the tick resolution returns the notes of the converted frame.
- Suspected bugs on the path: EPOS-BUG-021.
- Source: AUD.

#### EPOS-DEFER-002 - BoardHelpers::FindParent is hard-wired to the Asset Registry of the host project

- Area: BoardHelpers.
- Location: Source/Epos/EposSequence/Private/Board/BoardHelpers.cpp:46-75 (GetAssetsByClass :51, GetAsset() :56).
- Not testable today: Nothing is strictly untestable, but every fixture which adds or removes a board section scans the registry and loads every UBoardSequence of the host project: test time and load errors depend on the project content.
- Change needed: Make the parent lookup injectable (delegate or interface held by the module, defaulting to the registry scan).
- Tests unlocked: 0. No new test by itself; it makes the 'shared child' tests of EPOS-DEFER-088 writable with in-memory boards.
- Suspected bugs on the path: EPOS-BUG-012.
- Source: AUD.

### EposTracks (2 entries, 9 tests)

#### EPOS-DEFER-003 - UMovieSceneSingleCameraCutTrackInstance: input sorting and choice of the final cut

- Area: SingleCameraCutTrack.
- Location: Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutTrackInstance.cpp:397 (OnAnimate), :618 (OnEndUpdateInputs, sort :664-685); types defined in the .cpp (:111, :146, :155); hard-coded false at :445 (bCanBlend) and :494 (bLockPreviousCamera).
- Not testable today: Inputs sorted by hierarchical bias then latest start, pre-roll inputs separated from real cuts, choice between blending in / out / fully active: private functions using cpp-only types and fed by live sequence instances.
- Change needed: Extract the sorting and the final-cut selection into pure functions taking plain data, declared in an exported header. Decide EPOS-BUG-035 first: with blending disabled most of this code is unreachable.
- Tests unlocked: 6. Sort by bias; sort by latest start; pre-roll triage; blend-in choice; blend-out choice; single cut blending back. Only the first 3 mean something while blending is disabled.
- Suspected bugs on the path: EPOS-BUG-035.
- Source: AUD.

#### EPOS-DEFER-004 - FCameraCutGameHandler is hard-wired to a game world

- Area: SingleCameraCutTrack.
- Location: Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutGameHandler.cpp:36 (GetPlaybackController), :55 (ShouldHandleWorldCameraCuts), :98 (RestorePreAnimatedValue), :254 (SetCameraCut).
- Not testable today: In a running game: the view target of the player becomes the cut camera, the previous view target is restored, an unchanged target is not set again. It needs a game instance, a local player, a player controller and a camera manager.
- Change needed: Inject the controller / camera manager lookup, or accept a PIE or cooked-client test kind. A spike without production change (standalone UGameInstance and world, CreateLocalPlayer) was proposed and never run: the kind may drop to 'other'.
- Tests unlocked: 3. The view target becomes the cut camera; the previous view target is restored; an unchanged target is not set again.
- Manual check until changed: Play a storyboard in PIE (or a cooked client): the player view target changes to the camera of each shot at the cuts and is given back at the end.
- Source: AUD; P2 l.91, 217.

### EposNamingConvention (2 entries, 6 tests)

#### EPOS-DEFER-005 - FindSiblingNameElements with a sibling which is neither a board nor a shot

- Area: NamingConvention.
- Location: Source/EposEditor/EposNamingConvention/Private/NamingConvention.cpp:737-762 (CastChecked :750, checkNoEntry() :762); :811 FindNameElements (:827, :837 CastChecked<UBoardSequence>).
- Not testable today: Path generation when the section found at the frame plays a non-Epos sub-sequence (checkNoEntry), when the parent is a shot, when the root is not a board, or when the player has no root sequence (EPOS-BUG-043 / 044 for the last three).
- Change needed: Replace checkNoEntry() by an unset TOptional and guard the null sequence and the casts (guards which change behavior); then assert the fallback chain.
- Tests unlocked: 4. A non-Epos sibling is ignored; the parent is a shot; the root is not a board; a player without root sequence.
- Suspected bugs on the path: EPOS-BUG-043, EPOS-BUG-044.
- Source: AUD; HDR.

#### EPOS-DEFER-006 - IsIndexPropertyEnabled lambda duplicated in the four naming customizations

- Area: Settings customization.
- Location: Source/EposEditor/EposNamingConvention/Private/Settings/NamingConventionSettingsCustomization.cpp:98-107, :210-219, :333-342, :455-464.
- Not testable today: The number-format rows are enabled only when the pattern contains an index keyword.
- Change needed: Extract the lambda into one shared function. Route without change, never tried: read IsEnabled of the rows through an IPropertyRowGenerator (EPOS-BUG-049 is on these rows).
- Tests unlocked: 2. Rows enabled with an index keyword in the pattern; rows disabled without it.
- Suspected bugs on the path: EPOS-BUG-049.
- Source: AUD.

### EposTracksEditor (20 entries, 84 tests)

#### EPOS-DEFER-007 - ShotSequenceTools::UpdateChannel sets and restores the key group mode of the Sequencer

- Area: Tools (common).
- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:835-908 (actor overload; SetKeyGroupMode at :875 and :907; GetTransformKeys :482 reads GetKeyGroupMode() at :492, :515, :557, :596). Callers: MoveAndScaleActor :947, FitActorToCameraView :1016, EposSequenceTools_Camera.cpp:1206 (SetCameraFocalLengthAndScaleActor); Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:724, :734, :746; Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:2353, :2371, :2666, :2672.
- Not testable today: Anything started from another mode than KeyGroup: ISequencer::SetKeyGroupMode saves the Sequencer settings of the user at each call. The tool tests start their fixture in KeyGroup (no change, nothing saved), so 'the mode is given back' and 'only the asked channels are stored from KeyAll' are not tested. The library functions on an actor bound in the opened Sequencer, and the distance row and the two Fit buttons of the storyboard viewport, are left out for the same reason.
- Change needed: Pass the key group mode as a parameter down to GetTransformKeys / AddKeysToSection and remove both SetKeyGroupMode calls. This is also the fix of EPOS-BUG-292.
- Tests unlocked: 10. Tools (2): the key group mode of the Sequencer is unchanged after the tool; from KeyAll only the asked channels are stored. Library on a bound actor (3): MoveAndScaleActor, SetCameraFocalLengthAndScaleActor, FitActorToCameraView. Storyboard viewport (5): distance committed moves the actor; it scales the actor per the scale type; distance Fit button; focal length Fit button; undo of the committed distance. Writable now without change, not counted: about 3 tests of SetCameraFocalLengthAndScaleActor with a Sequencer already in KeyGroup. The 3 library tests may be writable the same way (not verified).
- Suspected bugs on the path: EPOS-BUG-292.
- Source: S15 l.28, 38, 64, 655, 939; S16 l.1060, 1161-1162; AUD.

#### EPOS-DEFER-008 - SCinematicBoardSectionThumbnails: insert lambdas of the '+' menus and lambdas of the take menu

- Area: CinematicBoardWidgets.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionThumbnails.cpp: HandleAddBoardBeforeComboButtonGetMenuContent :409 (lambdas :415, :432, :455, :472), HandleAddBoardAfterComboButtonGetMenuContent :525 (lambdas :531, :548, :571, :588), MakeTakeMenu :364 (SwitchTake lambda :384-386, CreateTake lambda :397-399).
- Not testable today: Shots and boards inserted from the '+' menus before and after a board section, and the take entries of the thumbnail tool bar: the code is in lambdas inside the menu builders. The tests call CinematicBoardTrackTools::InsertShot / InsertBoard and BoardSequenceTools::SwitchTake / CreateTake directly. The widget has no driver Id of its own.
- Change needed: Extract each insert lambda into a function taking the Sequencer, the section and the number of sequences (and the duration for the 'with duration' ones), and the two take lambdas into member functions. Alternative without extraction: widget Ids and Driven tests, see EPOS-DEFER-065.
- Tests unlocked: 10. Estimate. Insert (8): shot / board inserted before the section at its start frame; shot / board inserted after the section at its end; the four 'with duration' variants give the asked length. Take menu (2): the take entry switches the section to the chosen take; 'New Take' creates the next take of the shot (wiring only, the tools are tested).
- Source: P2 l.23, 81; AUD.

#### EPOS-DEFER-009 - IsAnimationInEditionMode reads the asset editor subsystem directly

- Area: Tools (animation, takes) and board section menus.
- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Animation.cpp:977-987 (ShotSequenceTools::IsAnimationInEditionMode, FindEditorsForAsset at :981) and :948 (BoardSequenceTools variant). Callers: EposSequenceTools_Take.cpp:46 (CreateTake) and :136 (SwitchTake); Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:1271, :1277, :1286 (BuildSectionContextMenu) and :1397 (AddTakesMenu); Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionThumbnails.cpp:64 and :78.
- Not testable today: Everything refused or disabled while an animation of the shot is opened in an editor. Simulating an opened editor needs a window or NotifyAssetOpened, which writes the recent assets list of the user. The 'false' answer alone cannot fail.
- Change needed: Inject the 'is edited' query: a replaceable predicate consulted first by ShotSequenceTools::IsAnimationInEditionMode (for example a static TFunction<bool( UOdysseyAnimation* )> set and reset through the nested class FTest). The CanExecute lambdas of the menus need no extraction: the tests already read the actions of the entries with FMultiBlock::GetDirectActions().
- Tests unlocked: 9. IsAnimationInEditionMode is true for an edited animation of the shot (Shot variant, Board variant: 2); CreateTake creates no take; SwitchTake changes nothing; the Takes sub-menu cannot execute; New Take cannot execute; a take entry of AddTakesMenu cannot execute; the tooltip of New Take carries the warning; all can execute when no animation is edited.
- Manual check until changed: Open an animation of a shot in the animation editor, then try New Take and a take switch on the board section: nothing must change, and the tooltip of New Take warns.
- Source: S15 l.56, 92, 179, 252, 656, 666, 841, 925, 972, 1005; AUD.

#### EPOS-DEFER-010 - Opening of the note editor from a note section or from the note list of a board section, and of the animation editor from a timeline key

- Area: NoteTrack and CinematicBoardWidgets.
- Location: Source/EposEditor/EposTracksEditor/Private/NoteTrack/SNoteSectionContent.cpp:32-41 (lambda EditNote, OpenEditorForAsset :40) and :173-188 (Ctrl + double click, OpenEditorForAsset :185); Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionNotes.cpp:167-173 (EditNote; tool bar :72-80; 'Edit...' entry :217-221) and :263-276 (double click, OpenEditorForAsset :273); SCinematicBoardSectionAnimations.cpp:1780 (SCinematicBoardSectionAnimationTimelineKeys::BuildKeyContextMenu: lambda EditAnimation :1782-1791, check() :1788 then OpenEditorForAsset :1790; lambda CanEditAnimation :1793-1801, FindEditorsForAsset :1797; 'Edit...' entry :1833-1837).
- Not testable today: That the button, the double click and 'Edit...' ask for the editor of the right note: UAssetEditorSubsystem::OpenEditorForAsset opens an asset editor window and writes the recent assets list of the user. The enabled state of the button is already Driven. Same for the 'Edit...' entry of a key of the animation timeline row: its two lambdas are local to BuildKeyContextMenu, the action opens the animation editor, and the CanExecute lambda reads the asset editor subsystem directly, so 'already opened' cannot be simulated (see EPOS-DEFER-009).
- Change needed: Inject the 'open the editor of this asset' step: one replaceable delegate shared by both widget files, default = OpenEditorForAsset. In SNoteSectionContent the lambda of the button must also become a member function. The same delegate serves the 'Edit...' entry of the timeline keys, whose CanExecute lambda should ask the replaceable 'is edited' query of EPOS-DEFER-009 instead of FindEditorsForAsset. Decide EPOS-BUG-173 with it: the check() of the action, fatal when an editor was opened between the menu creation and the click, becomes a quiet return (or stays, as decided).
- Tests unlocked: 8. Estimate. Note editor (5): the edit button of a note section asks for its note; Ctrl + double click on a note section asks for its note; the tool bar button / 'Edit...' of a note of a board section asks for that note; a double click on a note of the list asks for that note; a double click on a section without note opens nothing. Animation editor (3): the 'Edit...' entry of a timeline key asks for the animation of the key; it cannot execute while that animation is opened in an editor; executed while an editor is opened, it opens nothing and does not assert (EPOS-BUG-173: check() today, this test also waits for the decision). Not counted: the menu opened by a right click on the key and 'no Edit... entry for a key without animation', which need the Ids of EPOS-DEFER-061.
- Suspected bugs on the path: EPOS-BUG-173.
- Manual check until changed: Click the edit button of a note section holding a note: the note editor opens on that note. Right click a key of the animation timeline row, 'Edit...': the animation editor opens on the animation of the key; with that editor already opened the entry is disabled.
- Source: S15 l.103, 671, 1047, 1076, 1106; AUD.

#### EPOS-DEFER-011 - Property visibility predicates of the three settings menus

- Area: EposTracksToolbarHelpers.
- Location: Source/EposEditor/EposTracksEditor/Private/EposTracksToolbarHelpers.cpp:38-50 (MakeAnimationSettingsEntries :24), :75-84 (MakeAnimationActorSettingsEntries :61), :109-114 (MakeCameraSettingsEntries :95): three 'visible_property' lambdas given to IDetailsView::SetIsPropertyVisibleDelegate.
- Not testable today: Which properties of UEposTracksEditorSettings each menu shows. The animation filters take ParentProperties[0] as the root (:40, :77) and the camera filter takes Last() (:111): EPOS-BUG-151, to decide first for the nested members.
- Change needed: Extract the three lambdas into named functions 'bool ( const FPropertyAndParent& )' reached by a CppOnly wrapper (pattern of CallTextCommited, same file, :268). Route without production change, never proven: build the menu, find the details view in the widget tree and read IDetailsView::GetIsPropertyVisibleDelegate().
- Tests unlocked: 5. The AnimationSettings menu shows the members of AnimationSettings except Width; the AnimationActorSettings menu shows only AnimationActorSettings; the CameraSettings menu shows only CameraSettings; nested members (Filmback, LensSettings) are shown; the other root properties are hidden by the three filters. Not counted: one Driven test 'click on Camera Options opens a menu holding a details view' needs no change.
- Suspected bugs on the path: EPOS-BUG-151.
- Source: S15 l.69, 306, 657, 1051-1052; S16 l.1117; AUD.

#### EPOS-DEFER-012 - Thumbnails of the animation timeline built by FCinematicBoardSection

- Area: CinematicBoardTrack.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:754-876 (RebuildAnimationThumbnailDataInternal: empty thumbnail when the timeline section has no animation :766-767, when the time cannot be transformed to the board :771-773, when FApp::CanEverRender() is false :776-777), :878-963 (ReBuildAnimationsTimelineThumbnails: an empty thumbnail is skipped :925-929, FindChecked :952), :743 (GetAnimationTimelineThumbnails).
- Not testable today: The thumbnail entries of the timeline of a board section: without rendering the function returns an empty thumbnail before any data is built, for every key, so the two skip cases below cannot be told apart from it under -nullrhi. The list returned by GetAnimationTimelineThumbnails is never asserted today.
- Change needed: Make the texture building step replaceable (function or small interface taking the animation, the frame and the size), so the data part runs without rendering. The leak part of EPOS-BUG-159 is still undecided. EPOS-BUG-160, EPOS-BUG-193 and EPOS-BUG-328 sit on the same two functions and are given as fixed by the bug list, which the code confirms: 160 / 193 by commit cb63ab42c (the empty thumbnail is skipped at :925-929 before the FindChecked at :952), verified only as 'no assert' for the no-animation case; 328 by commit 2c604d41d (the FApp::CanEverRender() return at :776-777 comes before the render and the texture construction), verified without rendering only.
- Tests unlocked: 5. Estimate: one thumbnail entry per cut of the animation; the same rendering composition is taken from the pool, not rebuilt; entries are released when the section is rebuilt; no entry for a key of a timeline section without animation while the other keys keep theirs (EPOS-BUG-160 / 193); no entry for a key whose time cannot be transformed to the board (EPOS-BUG-160: the bug list says no test covers it).
- Suspected bugs on the path: EPOS-BUG-159, EPOS-BUG-160, EPOS-BUG-193, EPOS-BUG-328.
- Source: S15 l.996, 1004; HDR.

#### EPOS-DEFER-013 - Merge tolerance of the meta channels of FCinematicBoardSection

- Area: CinematicBoardTrack.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:600-610 (ReBuildCameraTransformMetaChannel), :640-656, :692-708, :982-998: the inner tolerance is computed four times from ConstructConverterForViewRange() (:506-524, fallback size 100 x 20 px at :513) and the outer-to-inner transform.
- Not testable today: The tolerance used to merge the meta keys, and so the key counts of the camera / animation transform / timeline / opacity meta channels of a section. Without window the width of the time slider falls back to an unnamed 100 px, so the value depends on a literal and on the view range of the fixture.
- Change needed: Extract one function computing the tolerance from an FTimeToPixel and the outer-to-inner transform, called at the four places and reached by FTest; or let the rebuild functions take the tolerance as a parameter. EPOS-BUG-332 is not on this path: it is about FViewCachedState (:98-150), whose stored view range the tolerance does not read; see EPOS-DEFER-261.
- Tests unlocked: 4. The tolerance is half a key width converted to frames of the inner sequence; it follows the time scale of the section; two cuts closer than the tolerance are one meta key; two cuts farther apart are two meta keys.
- Source: S15 l.95, 324, 350, 668, 1007, 1015; AUD.

#### EPOS-DEFER-014 - UEposTracksEditorSettings saves the configuration of the user

- Area: Settings.
- Location: Source/EposEditor/EposTracksEditor/Private/Settings/EposTracksEditorSettings.cpp:27-34 (SetDefaultSectionDuration, SaveConfig :33) and :39-62 (PostEditChangeProperty, SaveConfig :61, guard on EPropertyChangeType::Interactive :60).
- Not testable today: The setter and the 'saved or not' rule: SaveConfig() writes the saved Odyssey.ini of the user (the class is config=Odyssey). An edition in the Camera Options / Animation Options menus is not drivable for the same reason. EPOS-BUG-191 (no lower bound in the setter) is reachable only after the same change.
- Change needed: Route both saves through one protected virtual save function (a test subclass overrides it and counts the calls), or a replaceable save.
- Tests unlocked: 4. SetDefaultSectionDuration stores a new value; it does nothing for the same value; a non-interactive edit saves; an interactive edit does not save. One more Driven test (a value edited in a settings menu changes the settings) becomes possible.
- Suspected bugs on the path: EPOS-BUG-191.
- Source: S15 l.121-122, 400, 675; S16 l.1117; AUD.

#### EPOS-DEFER-015 - Duration conversions of the insert popup

- Area: CinematicBoardWidgets.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionThumbnails.cpp:657 (lambda OnDurationChanged), :671 and :754 (lambdas GetDuration).
- Not testable today: The default duration shown floored to a whole display frame; a typed value floored the same way and stored in seconds in the settings; the 'same duration' text.
- Change needed: Extract the three conversions into functions taking the tick resolution and the display rate; do not write the settings object directly.
- Tests unlocked: 4. Count of the audit (default duration shown, typed value floored, value stored in seconds, 'same duration' text).
- Source: AUD.

#### EPOS-DEFER-016 - 'Background Color' of the section context menu

- Area: CinematicBoardTrack (section context menu).
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:1097 (lambda GetColor) and :1105 (lambda SetColor) in BuildSectionContextMenu :1089; used by the color widgets :1117-1151.
- Not testable today: The color shown by the entry and the color written to the selected sections: lambdas bound to a color picker widget, not a menu action. The fallback color is EPOS-BUG-163 (always the board color, even for a shot). SetColor dereferences the cast of a selected section without check (:1112-1113).
- Change needed: Extract into members reached by FCinematicBoardSection::FTest: GetEffectiveBackgroundColor() and SetBackgroundColorOfSections( sections, color ) taking the sections, so the test does not depend on the selection of the Sequencer.
- Tests unlocked: 3. The effective color is the own color of the section when set; else the default of the settings (value to decide, EPOS-BUG-163); setting the color writes it to every given section.
- Suspected bugs on the path: EPOS-BUG-163.
- Manual check until changed: Right click a section, open 'Background Color', pick a color: the section is painted with it.
- Source: S15 l.90, 664, 1049; AUD.

#### EPOS-DEFER-017 - 'Edit Naming Elements' entry of the Advanced sub-menu

- Area: CinematicBoardTrack (section context menu).
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:1199 (lambda BulkEditSubSequence, CreatePropertyEditorToolkit inside) and :1221 (lambda CanBulkEditSubSequence), bound at :1245-1246 inside the SubMenuAdvanced lambda.
- Not testable today: Which sequences the entry sends to the property editor and when it can execute: both lambdas duplicate the same loop on the selected sections, and the execute part opens a property editor window. Only the presence of the entry is Driven.
- Change needed: Extract the collection of the sequences of the given sections into one member used by both lambdas; CanExecute is then 'the result is not empty'. The window opening stays in the lambda.
- Tests unlocked: 3. The function returns the sequence of each selected sub section; it skips a section without sequence and a section which is not a sub section; it returns nothing for an empty selection.
- Manual check until changed: Click 'Advanced > Edit Naming Elements' on a section: the property window opens on the sequences of the selected sections.
- Source: S15 l.91, 665, 1074; AUD.

#### EPOS-DEFER-018 - Active Channels toggles, per-axis entries

- Area: CinematicBoardTrack (section context menu).
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:1295-1336 (lambda MakeUIAction: execute :1304 with the transaction 'Set Active Channels', check state :1323), used by the Translation sub-menu :1342-1357 and the Rotation sub-menu :1360-1375.
- Not testable today: The X / Y / Z entries: they are built inside the lambdas of the sub-menus and reached only by hover, which is not reliable when driven. The group entries 'Translation' and 'Rotation' carry their action on the top menu and are reachable now.
- Change needed: Extract the execute and the check-state parts of MakeUIAction into named members taking the channels (ToggleActiveChannels, GetActiveChannelsCheckState), reached by FTest.
- Tests unlocked: 3. Toggling one axis of a section affecting the whole group removes only that axis; toggling an axis which is off turns it on; check state of one axis. Writable now without change, not counted: about 5 Core tests on the group entries through GetDirectActions() (toggle off of a set group, partly set group completed, checked / unchecked / undetermined, undo of 'Set Active Channels').
- Manual check until changed: Hover 'Translation' then click X, Y, Z (same for 'Rotation'): only the chosen axis is toggled and its check mark follows.
- Source: S15 l.93, 667, 1048, 1075; AUD.

#### EPOS-DEFER-019 - Outliner column of the lock button

- Area: SingleCameraCutTrack and CinematicBoardTrack.
- Location: Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutTrackEditor.cpp:201-264 (BuildOutlinerColumnWidget, choice :216-231); same logic in Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardTrackEditor.cpp:180-248 (choice :200-214).
- Not testable today: In which column the lock button is put when the Nav or KeyFrame columns are hidden: the choice reads Params.TreeViewRow->IsColumnVisible inside the widget builder, and the visibility is changed through a setter of USequencerSettings which saves the config.
- Change needed: Extract the choice into one function shared by both track editors, taking the column name and the visibility of Nav and KeyFrame. Route without production change, not proven: a fixture hook presetting ColumnVisibilitySettings by reflection before the Sequencer is created (then 4 Driven tests, 2 per track editor).
- Tests unlocked: 3. Lock button in Nav; in KeyFrame when Nav is hidden; in Edit when both are hidden.
- Source: S15 l.114, 392, 672, 1044; AUD.

#### EPOS-DEFER-020 - FMetaChannel::FindChannelEditorInterface for a channel type without registered editor

- Area: CinematicBoardTrack (MetaChannel).
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/MetaChannelProxy.cpp:158-166 (engine lookup at :162), :167-183 (FindFirstChannelEditorInterface, call :176), :186-188 (BuildDrawKeys).
- Not testable today: The null result for an unregistered channel type: ISequencerModule::FindChannelEditorInterface raises an engine ensure, which fails an automation test. The callers already skip a null result.
- Change needed: Make the lookup replaceable (injected function, default = the engine lookup) or avoid the ensure; the engine gives no public 'is registered' query. Decide EPOS-BUG-329 first. An unregistered channel USTRUCT is needed in a test header (the first reflected type of the test folders).
- Tests unlocked: 3. FindChannelEditorInterface is null for an unregistered type; FindFirstChannelEditorInterface skips such a sub key; BuildDrawKeys keeps the default draw params.
- Suspected bugs on the path: EPOS-BUG-329.
- Source: S15 l.74, 322, 808, 1013.

#### EPOS-DEFER-021 - ProjectAssetTools::CreateNote: search of the note factory

- Area: Tools (ResourceAssetTools).
- Location: Source/EposEditor/EposTracksEditor/Private/Tools/ResourceAssetTools.cpp:106-123 (lambda FindNoteFactory inside CreateNote :102, used :125, null return :126-127).
- Not testable today: The 'no factory supports UStoryNote' branch: the lambda iterates every UClass and the note factory of the plugin is always loaded, so the null case cannot be produced, even once extracted without parameter.
- Change needed: Extract FindNoteFactory into a static function taking the supported class, or let CreateNote receive the factory. EPOS-BUG-279 (empty 'Add Note' transaction when no note is created) is to decide with it.
- Tests unlocked: 2. The factory found for UStoryNote supports UStoryNote; null for a class no factory supports (with an injected factory: CreateNote returns null and adds no track).
- Suspected bugs on the path: EPOS-BUG-279.
- Source: S15 l.50, 658.

#### EPOS-DEFER-022 - ProjectAssetTools::CreateNote on a sequence which is not an Epos sequence

- Area: Tools (ResourceAssetTools).
- Location: Source/EposEditor/EposTracksEditor/Private/Tools/ResourceAssetTools.cpp:148 (IAssetTools::CreateAssetWithDialog) and :150 (check( new_note )); callers Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteTrackEditor.cpp:57, :569, :660.
- Not testable today: Note creation for a level sequence: it opens the modal 'create asset' dialog, and a cancel hits check( new_note ) (EPOS-BUG-152).
- Change needed: Split the dialog from the creation: inject the destination (path / name parameter, or a delegate asking the user) and return nullptr instead of the check; the three callers must handle a null note. Route without production change for the confirm path only, not proven: answer the modal from FSlateApplication::GetOnModalLoopTickEvent() (helper to bring to the Epos tests; needs a test Sequencer opened on a level sequence).
- Tests unlocked: 2. The note is created at the given destination without dialog; a cancel creates nothing and does not assert.
- Suspected bugs on the path: EPOS-BUG-152.
- Manual check until changed: On a ULevelSequence, add a note: the asset dialog opens; Cancel must not crash, OK must create the note at the chosen path.
- Source: S15 l.51, 221, 659; AUD.

#### EPOS-DEFER-023 - 'Set Thumbnail Time To ...' entry of the Thumbnails sub-menu

- Area: KeyThumbnail.
- Location: Source/EposEditor/EposTracksEditor/Private/KeyThumbnail/KeyThumbnailSection.cpp:89-98 (lambda inside the sub-menu delegate :74 of BuildSectionContextMenu :67; SetSingleTime :95, bDrawSingleThumbnails :96, SaveConfig :97).
- Not testable today: The effect of the entry: a lambda inside a sub-menu lambda, which also saves UMovieSceneUserThumbnailSettings in the ini of the user.
- Change needed: Extract the body into a protected member (for example SetSingleTimeToCurrentTime()) and keep SaveConfig() out of it; reach it by the existing FKeyThumbnailSection::FTest. Decide EPOS-BUG-177 first (global setting changed and saved as a side effect).
- Tests unlocked: 2. SetSingleTime receives the local time of the Sequencer in seconds; bDrawSingleThumbnails is turned on (the fixture restores the setting).
- Suspected bugs on the path: EPOS-BUG-177.
- Source: S15 l.78, 330, 661, 1014, 1073, 1122; AUD.

#### EPOS-DEFER-024 - Opacity sub-menus of the animation keys

- Area: CinematicBoardWidgets.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionAnimations.cpp:2652 (lambda SetOpacitySubMenu), :3069 (lambda CreateOpacitySubMenu).
- Not testable today: The sub-menus list the fixed opacity values and check the current one. The tools behind them are tested.
- Change needed: Extract the two sub-menu builder lambdas into functions. Low priority. A Driven route may exist (a sub-menu opened by a click is already driven for 'Advanced'), not tried.
- Tests unlocked: 2. List of values; checked value.
- Source: AUD.

#### EPOS-DEFER-025 - 'Change Camera' list of FSingleCameraCutSection::BuildSectionContextMenu

- Area: SingleCameraCutTrack.
- Location: Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutSection.cpp:106 (collection of the cameras of the editor world, early return on an empty list :156-159, sort :161, section 'Change Camera' :166).
- Not testable today: Only 'no Change Camera part when no other camera exists': the list is read from the editor world of the user, which may hold cameras.
- Change needed: Extract the collection and the sort into a function taking the world and the current camera.
- Tests unlocked: 1. The list is empty for a world whose only camera is the current one.
- Source: S15 l.116, 392, 673.

#### EPOS-DEFER-026 - ShotSequenceTools::DeleteAnimation destroys the actors through the level editor command

- Area: Tools (animation).
- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Animation.cpp:893-940 (GEditor->SelectActor :933, FLevelEditorActionCallbacks::ExecuteExecCommand( 'DELETE' ) :935).
- Not testable today: The possessed animation actor destroyed by DeleteAnimation: with the bare test Sequencer the command runs but the actor stays (test removed). Only the bindings are asserted.
- Change needed: To try first without change: the real editor fixture of the integration tests (FTestIntegrationStoryboard) or a Driven test. If it does not work: destroy the actors directly (UEditorActorSubsystem::DestroyActors) instead of the exec command.
- Tests unlocked: 1. DeleteAnimationDestroysThePossessedActor.
- Manual check until changed: Delete a possessed animation from the storyboard tools and check the actor leaves the level without dialog.
- Source: S15 l.464, 650; AUD.

### EposSequenceEditor (27 entries, 147 tests)

#### EPOS-DEFER-027 - FEncoderSettingsDetailsCustomization: codec presets, encoder list parsing, argument cleaning

- Area: Render.
- Location: Source/EposEditor/EposSequenceEditor/Private/Render/SRenderOptions.cpp:28 (class defined in the .cpp), :174 OnCodecPresetChanged (presets :185-194), :208 IsExecutablePathValid (ExecProcess :216), :224 UpdateCodecs ('-encoders' :233, ExecProcess :237, validity :288, :294), :298 CleanArguments (quotes :301-309, FString::Contains used as an index :313-314).
- Not testable today: The preset table, the parsing of the output of 'encoder -encoders', the codec validity and the cleaning of the arguments: inside methods which run the encoder executable of the user and write the engine settings object through property handles.
- Change needed: Extract pure functions declared in a private header: preset to codecs / container (taking the available encoders), ParseEncodersOutput( text ) to video / audio codec lists, CleanArguments( strings ). The customization only calls them.
- Tests unlocked: 12. Presets (3): MP4 with libopenh264, MP4 fallback to libx264, MOV. Parsing (3): header lines skipped, video list, audio list. Validity of a codec against the lists (1). CleanArguments (5): quotes on the output path, on the input file, not added twice; frame rate moved before the input and no move when already before (these 2 wait for EPOS-BUG-105).
- Suspected bugs on the path: EPOS-BUG-105.
- Source: S16 l.103, 338, 685-686; AUD.

#### EPOS-DEFER-028 - Lighttable button, combo and menu of the Sequencer tool bar

- Area: Board / Shot customizations.
- Location: Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:806 ExtendSequencerToolbar (lambdas GetLighttableTooltip :903, GetLighttableIcon :928, execute :956-979, CanExecute with the Odyssey mode test :980-990, combo :1011-1036), :1140 MakeLighttableMenu, :794 GetLighttableWarning; Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:556 (lambdas :637, :654, execute :685-688, CanExecute :690-698 without mode test, combo :714-732), :790 MakeLighttableMenu.
- Not testable today: Tooltip, icon and toggle of the button, which of button or combo is shown, and the per-animation entries of the menu. The lambdas are local to ExtendSequencerToolbar, the buttons have no stable locator, and on the board CanExecute needs the Odyssey drawing mode active.
- Change needed: Light part: FTest wrappers on MakeLighttableMenu of both customizations. Mechanic part: extract the tooltip / icon / toggle / CanExecute lambdas into member functions, make the 'Odyssey mode active' query of the board replaceable, and add a driver Id on the button and the combo.
- Tests unlocked: 12. Light exposure only (4): the menu lists one entry per animation, board and shot; an entry toggles that animation only, board and shot. Mechanic (8): tooltip says Enable when off / Disable when on (2); icon on / off (2); the toggle activates then deactivates the lighttable of the only animation (2); the same on a shot (1); board button disabled while the Odyssey mode is not active (1). One more possible: the warning is empty when the mode is active.
- Source: S16 l.71-72, 281, 674-675, 768, 1114; AUD.

#### EPOS-DEFER-029 - FImportImageSequenceConverter: structure and cell filling in one step which renders

- Area: Import.
- Location: Source/EposEditor/EposSequenceEditor/Private/Import/ImportImageSequenceConverter.cpp: constructor :34 (calls Convert() at :42), CreateBoardsRecursive :61, CreateBoard :93, CreateShotsRecursive :116 (CreateAnimation :137), CreateShot :142, CreateAnimation :165 (LoadImage :181, CreateTexture :182, ProjectAssetTools::CreateAnimation :200, ImportTextureSequence :213, CreateCameraWithAnimation :255). Render site: Source/IliadEditor/OdysseyPainterEditor/Private/Widgets/Import/OdysseyImportTexturesParameters.cpp:383 (Render, render resources used without null check :405-414).
- Not testable today: Any non-empty conversion, and the whole scenario 'import an image sequence then export it' (0 test): the constructor converts at once, each shot gets an animation, and the cells are filled by drawing the images in a render target, which does not exist with -nullrhi. Only the durations are tested, on an empty structure. It also blocks ImportImageSequence of the board library and the import type of the creation dialog.
- Change needed: Two changes. (a) Let the structure step run without the cell filling (constructor argument or separate step, so that CreateShotsRecursive does not call CreateAnimation). (b) Make the texture-to-cell step replaceable or skipped when nothing can render, or add the null checks in the render function of OdysseyPainterEditor. Alternative for (b) without production change: host the tests in the -RenderOffScreen run. The converter must be given an empty board (EPOS-BUG-110) and readable images (EPOS-BUG-111).
- Tests unlocked: 11. Estimate (the sources give 7 to 11, plus 1 for EPOS-BUG-531). With (a): one section per imported shot in the order of the structure; a '{board}' pattern gives one board per board id; the section of a shot lasts the sum of the durations of its images; the second imported shot is exported after the frames of the first one. With (b): a camera is created in each shot; one animation asset per shot named by the naming convention; one cell per image; exposure from the duration; one exported panel per imported image; ImportImageSequence of the library returns the created board (also needs EPOS-DEFER-044). With the null checks of (b), once EPOS-BUG-531 is decided: with no render resource (-nullrhi) the import of a readable image ends cleanly instead of crashing (import refused, or cells left empty: to decide); today that test would crash the editor.
- Suspected bugs on the path: EPOS-BUG-110, EPOS-BUG-111, EPOS-BUG-112, EPOS-BUG-531.
- Source: S16 l.95, 166, 320, 683; P2 l.118-129, 247-251; AUD.

#### EPOS-DEFER-030 - Entries of the 'Viewport Display Settings' menu save the settings

- Area: StoryboardViewport.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardViewportSettings.cpp:56 GetMenuContent (SaveConfig in the 8 Execute lambdas at :67, :89, :111, :133, :153, :175, :203, :254), :279 OnCameraBoundsColorBlockMouseButtonDown (OnColorCommitted lambda, SaveConfig :293, OpenColorPicker :301).
- Not testable today: A click on any of the 8 toggle entries and a color committed for the shade of the camera bounds: each lambda calls UEposSequenceEditorSettings::SaveConfig (config=Odyssey: the saved Odyssey.ini of the user). Only the check states and the opening of the menu are tested. The existing FDrivenTestUserConfigSectionGuard only handles EditorPerProjectUserSettings.ini.
- Change needed: Extract the Execute lambdas and the color lambda into named functions and route the save through one replaceable point.
- Tests unlocked: 10. One per toggle entry (8: executing it flips its setting); the committed color is written to CameraBoundsShadeColor; one Driven test 'a click on an entry hides the matching row of the viewport'.
- Source: S16 l.135, 379-380, 663, 699, 1111, 1139-1140, 1164; AUD.

#### EPOS-DEFER-031 - SExportPDFSettings cannot be constructed without rendering

- Area: Export (PDF).
- Location: Source/EposEditor/EposSequenceEditor/Private/Export/PDF/SPDFExportDialog.cpp:58 Construct (FScopedSlowTask :97), :176 GetPageRatio, :193 GlobalSettingsChanged (SaveConfig :195, FScopedSlowTask :208), :232 GetFullPath, :242 GetErrorText, :262 CanExportStoryboard; no nested class FTest.
- Not testable today: Page ratio, full path text, error text, CanExport rule and the rebuild of the preview: they need a constructed widget, and Construct opens a slow task dialog and builds the preview with rendered textures; GlobalSettingsChanged saves the config.
- Change needed: Split Construct so that the preview building is a separate step a test can skip (or turn the rules into static functions taking the options), separate the SaveConfig, then add the nested class FTest. Alternative: run with -RenderOffScreen and guard the ini (then light exposure).
- Tests unlocked: 8. Page ratio per orientation (2); error text for an empty path and for an empty file name (2); CanExport false while an error is shown (1); full path text (1, its '.pdf' rule is EPOS-BUG-096); a settings change recreates the preview from the new class and detaches it when the class is empty (2).
- Suspected bugs on the path: EPOS-BUG-096, EPOS-BUG-104.
- Source: S16 l.87, 308, 663, 680, 1118; AUD.

#### EPOS-DEFER-032 - SNewStoryboardSettings::OnCreateStoryboard does the level step, the creation, the opening and the window close in one function

- Area: StoryboardCreationDialog.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardCreationDialog/NewStoryboardDialog.cpp:783-838 (CreateNewStreamingLevel :793, NewBlankMap :802, SaveMap :806, BoardSequenceTools::CreateBoard :815, OpenEditorForAsset :821, FImportImageSequenceConverter :830, RequestDestroyWindow :835); 'Create Storyboard' button :450-452 (no driver Id). Unused wrappers: Tests/Access/EposSequenceEditorTestAccess_NewStoryboardSettings.h:57-62, EposSequenceEditorTestAccess_CppOnly.h:191-192, NewStoryboardDialog.cpp:931-935.
- Not testable today: The click on 'Create Storyboard': NewBlankMap replaces the editor map, OpenEditorForAsset writes the recent assets of the user (EPOS-BUG-518, a test note), the import type runs the converter, and the parent window is needed. The integration tests reproduce line 815 only. The wrapper exists and is called by no test.
- Change needed: Split OnCreateStoryboard: (1) the level step behind a function a test can skip or redirect to the sandbox; (2) the board creation returning the board; (3) the opening of the editor and the image sequence conversion behind a replaceable step (same opener as EPOS-DEFER-044); (4) the window close kept in the click handler. Point the existing wrapper at the extracted function.
- Tests unlocked: 8. Estimate: the board is created at the path and name of the settings through the handler; the opening is asked for the created board; nothing is created nor opened when the creation fails; the window is closed after the creation; the import type gives the Sequencer to the image sequence converter (also needs EPOS-DEFER-029); NewSublevel adds a streaming sublevel; NewLevel saves the level at LevelPath / LevelName (after EPOS-BUG-118); one Driven click on the button (needs an Id).
- Suspected bugs on the path: EPOS-BUG-118, EPOS-BUG-518.
- Source: S16 l.149, 406, 663, 827-828, 1079, 1109, 1127; P2 l.11, 13, 125; AUD.

#### EPOS-DEFER-033 - Void functions of the shot library called without current Sequencer

- Area: Blueprint libraries.
- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:483 StepToNextShot, :495 StepToPreviousShot, :509 CreateCameraWithAnimation, :525 CreateAnimation, :541 ActivateLighttable, :553 DeactivateLighttable, :577 CreateAnimationCut, :594 RenameBinding (shot library); :179 and :202 (CreateCameraWithAnimation / CreateAnimation of the board library).
- Not testable today: The 'no current Sequencer' guard: it returns before anything is done and the functions take no sequence, so nothing can be observed; without the guard the null Sequencer is dereferenced at once.
- Change needed: Give the refusal an observable result: raise a script error in the guard (as the helper at :1246 does for SetTrackFilterActive) or return bool. It changes the scripting behavior or the Blueprint signature: user decision.
- Tests unlocked: 8. One per shot library function (8 removed tests). With the same change, 2 more for the two board library functions (not counted).
- Source: S16 l.850-852, 1030.

#### EPOS-DEFER-034 - FEposSequenceFBXInterop: code between the guard and the dialogs

- Area: Misc.
- Location: Source/EposEditor/EposSequenceEditor/Private/Misc/EposSequenceFBXInterop.cpp: ImportFBX :36 (ImportFBXWithDialog :62), ImportFBXOntoSelectedNodes :65 (dialog :85), ExportFBX :88 (file types :101-131, SaveFileDialog :136, selection collection :155-182), ExportFBXInternal :223 (FillExportOptions :235, hyperlink :263); no nested class FTest. Callers: Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1491, :1509 and Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:1167, :1185.
- Not testable today: The binding names given to the import, the bindings and tracks gathered for the export, the list of file types, and the file written: inline code between the guard and a native file dialog or the FBX options UI. Only the presence of the 'Import...' / 'Export...' entries is Driven.
- Change needed: Extract functions: file types and exporter list; bindings and tracks of the selection; binding-name map of each import. Split ExportFBXInternal into the options step and an export step taking the options and the file name. Add a nested class FTest. To check when writing: whether FillExportOptions shows its dialog in an unattended run.
- Tests unlocked: 7. File types start with FBX and list the exporters supporting the sequence; a selected binding is collected with its child bindings; a selected track is collected; nothing selected exports every root track; the name map of ImportFBX holds the top-level bindings only; the map of ImportFBXOntoSelectedNodes holds the selected bindings; an FBX file is written for the focused sequence with given options (Assets kind).
- Suspected bugs on the path: EPOS-BUG-498, EPOS-BUG-499.
- Source: S16 l.151-152, 409-411, 615, 704-705, 1115, 1155; AUD.

#### EPOS-DEFER-035 - FSceneRenderer is not replaceable

- Area: Export.
- Location: Source/EposEditor/EposSequenceEditor/Private/Export/SceneRenderer.h:16 (class FSceneRenderer, RenderPlane :21-22); users: Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/ExportImageSequenceExporter.cpp:45, Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFBlueprintLibrary.cpp:150 (GetPanelTexture2D, RenderPlane :165), Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:758 (ExportAsPDF), :779 (ExportAsImageSequence).
- Not testable today: Everything after the guards of ExportAsImageSequence / ExportAsPDF with an opened Sequencer, the files written by the image exporter, and GetPanelTexture2D beyond its two guards: all go through RenderPlane, impossible with -nullrhi.
- Change needed: Make the renderer replaceable (interface or injected factory returning the samples) so that a test gives a CPU image of a known size.
- Tests unlocked: 7. Estimate: one image file written per panel; ExportAsImageSequence returns true with a Sequencer; the texture of GetPanelTexture2D has the camera aspect ratio, the default height 512, the given height, alpha 255; ExportAsPDF reaches the exporter. EPOS-BUG-085 to 099 are on these paths.
- Source: S16 l.11, 192, 289, 305.

#### EPOS-DEFER-036 - Import image sequence type of SNewStoryboardSettings

- Area: StoryboardCreationDialog.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardCreationDialog/NewStoryboardDialog.cpp: Construct import branches (:151-155, :211-217, :220 MakePanelItems), ImportImageSequenceSettingsChanged :594 (SaveConfig :596), ImportImageSequence :602-626, GetActiveTabIndex :629, MakePanelItems :637 (CreateThumbnail :661); Source/EposEditor/EposSequenceEditor/Private/Import/SImportPanelTileView.cpp:24-37 (FImportPanelItem::CreateThumbnail); only factory: MakeNewStoryboardCreationSettings :889.
- Not testable today: The import dialog: no test factory exists for that type; with a folder MakePanelItems creates a texture and a brush never freed per tile (EPOS-BUG-114), ImportImageSequence keeps stale tiles on an early return (EPOS-BUG-117), and the settings change saves the config.
- Change needed: Light part, not blocked: a cpp-only factory for EDialogType::kImportImageSequence (with an empty ImageSequencePath Construct builds no tile). Mechanic part: separate the SaveConfig from ImportImageSequenceSettingsChanged and make the thumbnail creation of MakePanelItems replaceable or deferred.
- Tests unlocked: 7. Factory only (4): the dialog starts on the import tab; the tab index is not shifted; create is disabled while the image sequence path is empty; the storyboard name is taken from the folder name. After EPOS-BUG-114 (1): the tiles follow the folder of the settings. After EPOS-BUG-117 (2): an empty folder gives no tile; an importer error clears the tiles.
- Suspected bugs on the path: EPOS-BUG-114, EPOS-BUG-117.
- Source: S16 l.150, 407, 703, 830, 1110, 1118, 1129.

#### EPOS-DEFER-037 - FExportPDFExporter::Export: window size, image fit, output path

- Area: Export (PDF).
- Location: Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFExporter.cpp:54 (Export; setjmp :77, HPDF_Page_SetSize :123, window size :128-136, FWidgetRenderer::DrawWindow :189, image fit :269-286, output folder and '.pdf' :306-313).
- Not testable today: The window size from the page ratio, the placement of the image in the page, the rule of the output path: all inline in one long function mixing UMG rendering, libharu calls and setjmp error handling.
- Change needed: Extract three pure functions (window size from the ratio, fitted image rectangle, output file path) with a nested class FTest; the path function should be shared with the dialog (EPOS-BUG-096). Replace setjmp / longjmp by a status return (EPOS-BUG-097). Decide EPOS-BUG-099 with the fit function: the margin of the image is all zeros at :269-270 (dead code, the image always fills the page), and the expected rectangle of the two fit tests depends on it.
- Tests unlocked: 6. Window 1920 on the long side for a landscape and for a portrait page (2); image fitted by width and by height (2); '.pdf' appended when missing and not doubled when present (2).
- Suspected bugs on the path: EPOS-BUG-096, EPOS-BUG-097, EPOS-BUG-099.
- Source: S16 l.88-89, 306, 681-682; AUD.

#### EPOS-DEFER-038 - Actor filter of the actor picker list

- Area: StoryboardViewport.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:2558 OnActorPickerListMenuContent, lambda IsActorValidForAssignment :2577 (given to the outliner filter :2636), :2538 GetCameraFrustum, :2488 CreateSceneViewFromCamera.
- Not testable today: Which actors the picker offers: static or skeletal mesh actors only, never an animation actor, a camera or a child actor, and only inside the camera frustum. The frustum comes from a scene view, which needs a viewport and a scene.
- Change needed: Extract the lambda into a function taking the actor and an optional frustum, with an FTest or cpp-only wrapper.
- Tests unlocked: 5. A static mesh actor inside the frustum is accepted; the same actor outside is refused; any actor is refused without frustum; a camera / an animation actor is refused; an actor of another class is refused.
- Source: S16 l.132, 697, 1119; AUD.

#### EPOS-DEFER-039 - SNewStoryboardSettings::StoryboardSettingsChanged sanitizes then saves

- Area: StoryboardCreationDialog.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardCreationDialog/NewStoryboardDialog.cpp:575-591 (sanitizing :578-586, SaveConfig :588, ForceRefresh :590); partial duplicate in ImportImageSequence :616-619 (storyboard name and path only).
- Not testable today: The sanitizing of the storyboard name / path and of the level name / path: the handler then saves UStoryboardSettings (config=Odyssey). Not driven for the same reason.
- Change needed: Extract the sanitizing into a function taking a UStoryboardSettings, called by the handler and by ImportImageSequence, with its FTest wrapper.
- Tests unlocked: 5. Storyboard name, storyboard path, level name, level path each sanitized (4; they mostly pin engine functions, 2 would be enough); one Driven test 'a name typed in the details view updates the full path line'.
- Source: S16 l.148, 404, 702, 1108, 1126; AUD.

#### EPOS-DEFER-040 - FEposSequencePipelineRenderer::RenderMovie: modal window, job, tab in one function

- Area: Render.
- Location: Source/EposEditor/EposSequenceEditor/Private/Render/EposSequencePipelineRenderer.cpp:35-139 (modal options window :37-58 shown when mPrimaryConfig is null, transient level sequence :62-70, global queue :74, job lookup and DeleteJob :77-86, SetPresetOrigin :102, shots enabled :123-131, TryInvokeTab :138); EposSequencePipelineRenderer.h:26 (private mPrimaryConfig, no nested class FTest).
- Not testable today: The job created in the movie render queue: the function opens a modal window, works on the global queue with its own transactions and always ends by opening the render queue tab.
- Change needed: Extract :72-136 into a function creating the job of a sequence in a given UMoviePipelineQueue with a given config, called by RenderMovie, which keeps the modal window and the tab.
- Tests unlocked: 4. A job is created for the transient level sequence in the given queue; the given config is the preset origin of the job; every shot of the job is enabled; a ULevelSequence passed directly is used as is. A fifth test, 'an existing job of the same sequence is replaced, not doubled', waits for EPOS-BUG-116.
- Suspected bugs on the path: EPOS-BUG-116.
- Source: S16 l.101, 334, 340, 684; P2 l.139; AUD.

#### EPOS-DEFER-041 - SetThumbnailScaleMultiplier of the two UI settings classes saves the configuration

- Area: Import / Export settings.
- Location: Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/ExportImageSequenceSettings.cpp:54-59 and Source/EposEditor/EposSequenceEditor/Private/Import/ImportImageSequenceSettings.cpp:44-49 (SaveConfig :58 and :48); consumers Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/SImageSequenceExportDialog.cpp:210-232 and Source/EposEditor/EposSequenceEditor/Private/StoryboardCreationDialog/NewStoryboardDialog.cpp:669-690.
- Not testable today: The setter of both classes and the dialog function calling it: they save the user configuration. The item size the dialogs compute from the multiplier is not tested either, but that part needs no mechanic change.
- Change needed: Mechanic: take SaveConfig out of the setter (explicit save by the dialog). Light: add GetItemScaledWidth / GetItemScaledHeight to SNewStoryboardSettings::FTest and set the member through the existing accessor GetThumbnailScaleMultiplierMember. If neither is done, delete the two orphan access headers and the 'class FTest;' of ExportImageSequenceSettings.h:136 and ImportImageSequenceSettings.h:92.
- Tests unlocked: 4. Mechanic (2): the multiplier set through each dialog is the one used afterwards. Light (2): the item size of each dialog follows the multiplier (certain for SNewStoryboardSettings, to verify for the export dialog).
- Source: S16 l.81, 96, 298, 323, 942, 1064.

#### EPOS-DEFER-042 - 'Open ... Settings' commands and double click on the info bar

- Area: Commands.
- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorCommands.cpp:118-135 (OpenSequenceEditorSettings, OpenTrackEditorSettings, OpenNamingConventionEditorSettings: ISettingsModule::ShowViewer); info bar OnDoubleClicked lambda at Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1085 (board only).
- Not testable today: Running the three commands or double clicking the info bar: ShowViewer opens the Settings viewer tab, which leaves a tab to close and may save the editor layout. The mapping and the menu entries are tested.
- Change needed: Route the three callbacks through one function taking ( container, category, section ) whose ShowViewer call is replaceable, and make the double click call a named function. Low value.
- Tests unlocked: 4. Each command asks for Editor / Plugins / its section (3); the double click on the info bar of a board asks for the sequence editor settings (1).
- Manual check until changed: In the Sequencer of a board, click each of the three 'Open ... Settings' entries, then double click the info bar: the Settings tab opens on the matching section.
- Source: S16 l.273, 388, 1116.

#### EPOS-DEFER-043 - FExportImageSequenceOptionsCustomization::OnImageSizeChanged (aspect lock)

- Area: Export (image sequence).
- Location: Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/ExportImageSequenceSettingsCustomization.cpp:159 (OnImageSizeChanged, clamps :189-190, bound :118-120).
- Not testable today: Editing the width recomputes the height from the aspect ratio and conversely, both clamped to 128..10000; the first call only caches the size. Private handler working on property-handle memory of a live details panel.
- Change needed: Extract a pure function (previous size, new size, ratio gives corrected size). Decide what a zero ratio and a clamp breaking the ratio give (EPOS-BUG-102).
- Tests unlocked: 4. Width edited; height edited; clamp; first call.
- Suspected bugs on the path: EPOS-BUG-102.
- Source: AUD.

#### EPOS-DEFER-044 - UEposSequenceEditorBlueprintLibrary::OpenEposSequence opens through the asset editor subsystem

- Area: Blueprint libraries.
- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:638-646 (OpenEditorForAsset :642); UBoardSequenceEditorBlueprintLibrary::ImportImageSequence :151-173 (OpenEposSequence :162, converter :170); Source/EposEditor/EposSequenceEditor/Private/Board/AssetDefinition_BoardSequence.cpp:80 and Source/EposEditor/EposSequenceEditor/Private/Shot/AssetDefinition_ShotSequence.cpp:80.
- Not testable today: OpenEposSequence on a real sequence: OpenEditorForAsset writes the recent assets of the user and opens the toolkit standalone without host, which asserts in the engine headless. It also blocks ImportImageSequence with valid options and the 'open' step of a script chain.
- Change needed: Make the opening replaceable: a static opener used by OpenEposSequence (default = OpenEditorForAsset), or an internal overload taking the toolkit mode and host, so that a test opens through FTestSequenceEditorToolkit.
- Tests unlocked: 3. Opening a board opens its editor and returns true; opening a shot does the same; a script chain open, focus, insert works with facade calls only. Writable now without change, not counted: a null sequence returns false.
- Source: S16 l.37, 166, 191, 670; P2 l.16, 99-100, 125.

#### EPOS-DEFER-045 - FEposSequenceEditorToolkit::Initialize forces the movie renderer name

- Area: Toolkit.
- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorToolkit.cpp:152 (Initialize), :201 (ViewParams.UniqueName), :213-219 (renderer name compared with the Epos and the Export renderer labels, SetMovieRendererName :218).
- Not testable today: The toolkit forcing the Epos movie renderer when another one is stored: the toolkit, then the fixture, would save a test value into the Sequencer settings section of the user.
- Change needed: Extract the 'force the renderer name' step into a function taking the USequencerSettings (testable on a transient object), or make the settings name injectable.
- Tests unlocked: 3. A renderer name other than the two of the plugin is replaced by the Epos one; the Epos name is left as is; the Export renderer name is left as is.
- Suspected bugs on the path: EPOS-BUG-348.
- Source: S16 l.7, 9, 254, 335.

#### EPOS-DEFER-046 - FExportImageSequenceExporter::Export: file path of a panel

- Area: Export (image sequence).
- Location: Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/ExportImageSequenceExporter.cpp:28 (Export; FormatName :36, MakeValidFileName :40, path :42, RenderPlane :44-45, ImageTask->Filename :52).
- Not testable today: The path of the image file of each panel: computed inline just before the render. The class has no nested class FTest.
- Change needed: Extract :34-42 into a function returning the path of a panel (false when the pattern cannot be formatted), reached by a nested class FTest.
- Tests unlocked: 3. The path is the export folder plus the formatted name; characters not valid in a file name become '+'; a panel whose name cannot be formatted gives no path. The extension and the duplicates wait for EPOS-BUG-091 / 092.
- Suspected bugs on the path: EPOS-BUG-091, EPOS-BUG-092.
- Source: S16 l.83, 289, 679; P2 l.110; AUD.

#### EPOS-DEFER-047 - ExportStoryboardDialog: lookup of the Sequencer of the storyboard

- Area: Export.
- Location: Source/EposEditor/EposSequenceEditor/Private/Export/ExportDialog.cpp:363 OpenExportImageSequenceDialog (lookup :365-379, modal :403) and :419 OpenExportPDFDialog (lookup :421-435, modal :466).
- Not testable today: The link 'Epos editor registered to the level editor, the export finds its Sequencer': inline in two functions which open a modal window.
- Change needed: Extract the lookup (duplicated) into one function returning the Sequencer and the focused sequence id for a root sequence. OpenExportPDFDialog is a copy of the first function, without caller in the plugin (EPOS-BUG-084, counted in EPOS-DEFER-180). The bugs of the dialogs opened after the lookup are not on this path: see EPOS-DEFER-031, EPOS-DEFER-043 and EPOS-DEFER-073.
- Tests unlocked: 3. The Sequencer of the storyboard opened in the real editor is found from its root sequence; the returned id is the focused sequence; a sequence not opened gives no Sequencer (this last one is writable now: the function returns before any window).
- Suspected bugs on the path: EPOS-BUG-084.
- Source: P2 l.113; AUD.

#### EPOS-DEFER-048 - Sequence visitors local to a function

- Area: Export.
- Location: Source/EposEditor/EposSequenceEditor/Private/Export/ExportConverter.cpp:182 (struct FSequenceShotVisitor in Convert :176); Source/EposEditor/EposSequenceEditor/Private/Export/ExportGlobalSettings.cpp:24 (FSequenceCameraVisitor); Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/ExportImageSequenceNamingFormatter.cpp:123 (FSequenceShotVisitor in GetShot :121).
- Not testable today: Each visitor alone. Low value: the results are already observed through Convert, the aspect ratio and the formatter tests.
- Change needed: Move the three local structs to file scope or to a private header, with cpp-only wrappers.
- Tests unlocked: 3. One per visitor: collects only the shots of the visited hierarchy in playing order; collects the camera sections with their ratios; finds the shot section under the panel frame.
- Source: S16 l.82, 678.

#### EPOS-DEFER-049 - Icon and sub-menu lambdas of the three viewport tool bar entries

- Area: StoryboardViewport.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:114 AddOverlayOptionsEntry, :188 AddStoryboardSettingsEntry, :241 AddPanZoomRotateEntry; cpp-only wrappers :3229, :3235, :3241.
- Not testable today: The icon and the sub-menu content of the three entries; only 'entry added / not added' is tested.
- Change needed: Extract the icon and sub-menu lambdas into named functions with cpp-only wrappers.
- Tests unlocked: 3. One per entry: the icon follows the picked overlay; the sub-menu holds the settings menu; the sub-menu holds the rotation and zoom entries.
- Source: S16 l.127, 133, 700, 1112.

#### EPOS-DEFER-050 - Color widgets of the safe frame and letterbox settings

- Area: StoryboardViewport (FilmOverlays).
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/FilmOverlays.cpp:28 WidgetHelpers::CreateColorWidget( getter, setter ), :55 overload on a raw FLinearColor*, used :374 (safe frame), :495 (letterbox).
- Not testable today: A tint picked in the color widget of a safe frame and of the letterbox: lambdas writing through a raw pointer, reached only through the inline color picker. The main tint is already tested.
- Change needed: Replace the raw-pointer overload by named getter / setter functions of the overlay. Low value.
- Tests unlocked: 2. A committed color sets the tint of a safe frame; of the letterbox.
- Source: S16 l.118-119, 690-691.

#### EPOS-DEFER-051 - Actions of the cinematics menu open modal dialogs

- Area: Module.
- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorModule.cpp:105-124 (two MapAction lambdas calling NewStoryboardDialog::OpenCreationDialog :114 and OpenImportImageSequenceDialog :122).
- Not testable today: What the two mapped commands do; only their mapping is tested.
- Change needed: Extract the two lambdas into member functions and make the dialog opening replaceable. Low value.
- Tests unlocked: 2. Each command asks for its own dialog type.
- Source: S16 l.141, 389, 701.

#### EPOS-DEFER-052 - FEposSequenceEditorModule::RegisterSettings: two-step load of the Sequencer settings

- Area: Module.
- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorModule.cpp:183 (LoadConfig of BaseOdyssey.ini :199-200, then LoadConfig() :203).
- Not testable today: The settings take their defaults from the ini of the plugin and the saved values of the user override them: done once at module start on the real files (EPOS-BUG-320).
- Change needed: Extract a function taking the two config sources so a test feeds temporary ini files. Low value.
- Tests unlocked: 2. Plugin defaults applied; user value wins.
- Suspected bugs on the path: EPOS-BUG-320.
- Source: AUD.

#### EPOS-DEFER-053 - FImportImageSequenceImporter::Build: 'no folder' and 'no file' give the same failure

- Area: Import.
- Location: Source/EposEditor/EposSequenceEditor/Private/Import/ImportImageSequenceImporter.cpp:40 (Build; 'no folder to list' :44, FindFiles :49, 'no file to load in' :56).
- Not testable today: The empty-path guard cannot be told from the 'no file' guard without asserting part of the error text.
- Change needed: Return a distinct reason (enum) from Build. Alternative without production change: the user accepts an assertion on the start of the error text.
- Tests unlocked: 1. An empty folder path is refused for the reason 'no folder'.
- Source: S16 l.551, 786.

## Light exposures not done

A wrapper in a nested class FTest, a cpp-only wrapper, an accessor, a widget Id or an export macro is enough. No behavior change.

### EposSequence (1 entries, 2 tests)

#### EPOS-DEFER-054 - FindSpawnedObjectOrTemplate (file-static)

- Area: EposSequenceHelpers.
- Location: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:265-293 (callers :311, :350, :491, :543, :1201).
- Not testable today: The rules which the public callers hide by filtering on the actor class.
- Change needed: A wrapper exported with EPOSSEQUENCE_API (the tests of EposSequence are hosted in EposTracksEditor), or the tests hosted in EposSequence. No nested class FTest exists in a runtime module today.
- Tests unlocked: 2. A bound object which is not an actor wins over the template; a null template is skipped. The other rules are observable through the public callers.
- Suspected bugs on the path: EPOS-BUG-255.
- Source: S15 l.127, 131, 426, 677; AUD.

### EposTracks (3 entries, 7 tests)

#### EPOS-DEFER-055 - UMovieSceneSingleCameraCutSection::ComputeInitialCameraCutTransform is not exported

- Area: SingleCameraCutTrack.
- Location: Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutSection.cpp:153; Public header :24 (UCLASS(MinimalAPI)), :114, :124-128 (private UPROPERTY members).
- Not testable today: No binding or no transform track gives no transform; a keyed track gives the transform at the section start; a recompute after removing the track clears it. Low value.
- Change needed: Add EPOSTRACKS_API to the function (the members are readable by reflection).
- Tests unlocked: 3. The three cases above.
- Source: AUD.

#### EPOS-DEFER-056 - World gating of the camera cut handlers

- Area: SingleCameraCutTrack.
- Location: Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutEditorHandler.h:41-47, .cpp:21; MovieSceneSingleCameraCutGameHandler.h:37-43, :82, .cpp:36, :55.
- Not testable today: An editor world is handled by the editor handler and refused by the game handler, and a game world the other way round.
- Change needed: Move the two headers to Public and add EPOSTRACKS_API to the two predicates and to GetPlaybackController (the move alone does not link).
- Tests unlocked: 2. Editor world; game world with a game instance.
- Source: AUD.

#### EPOS-DEFER-057 - BuiltInEasingTypeToBlendFunction (file-static)

- Area: SingleCameraCutTrack.
- Location: Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutGameHandler.cpp:156 (called :372).
- Not testable today: Conversion of an easing type to the blend function of the camera manager. Unreachable while the track declares no easing support.
- Change needed: Declare the function with EPOSTRACKS_API in a visible header, only if blending is re-enabled (EPOS-BUG-035).
- Tests unlocked: 2. Supported types map to their function and exponent; unsupported types give linear.
- Suspected bugs on the path: EPOS-BUG-035.
- Source: AUD.

### EposPattern (2 entries, 11 tests)

#### EPOS-DEFER-058 - SPatternTextBox handlers and the pattern rows of the four naming customizations

- Area: SPatternTextBox.
- Location: Source/EposEditor/EposPattern/Public/SPatternTextBox.h:22, :39-66 (private handlers); Source/EposEditor/EposPattern/Private/SPatternTextBox.cpp:146, :159, :192, :205; Source/EposEditor/EposNamingConvention/Private/Settings/NamingConventionSettingsCustomization.cpp:88, :199, :323, :445 (SNew) and :93, :204, :328, :450 (OnVerifyPattern_Raw).
- Not testable today: The widget has no test: error set when the verify delegate refuses the pattern, cleared when it accepts, never set when unbound; the handle written only when the text differs; IsKeywordUsed; keyword click copying the keyword. And which keywords each of the four rows accepts.
- Change needed: A nested class FTest on SPatternTextBox (handlers, keyword list, error state). The tests are hosted in EposNamingConvention (property handle from an IPropertyRowGenerator on a transient settings object).
- Tests unlocked: 10. Widget logic (6); one per pattern row (board, shot, camera, animation): the row refuses an unknown keyword and accepts the keywords of its list (4).
- Source: AUD; P2 l.159.

#### EPOS-DEFER-059 - SPatternTextBox driven through Slate events

- Area: SPatternTextBox.
- Location: Source/EposEditor/EposPattern/Private/SPatternTextBox.cpp:21 (Construct: no driver Id).
- Not testable today: Typing an invalid pattern in the box shows the error.
- Change needed: SLATEDRIVER Ids in Construct. The host module has no Driven test utilities yet.
- Tests unlocked: 1. Typing an invalid pattern shows the error.
- Source: AUD.

### EposTracksEditor (12 entries, 81 tests)

#### EPOS-DEFER-060 - Animation rows of a board section

- Area: CinematicBoardWidgets.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionAnimations.cpp:181 (file-static ToggleKeysAreaVisibility5), :205 (class SCinematicBoardSectionAnimationTitle, cpp-only), :2837, :3233 (CreateAnimation), :3250 (MakeCreateAnimationMenu, SaveConfig :3326); SCinematicBoardSectionAnimations.h:51 (mPossessables).
- Not testable today: Expand / collapse, eye, detach, create-cut and lighttable buttons with their enabled states; rename by Enter; selection by click; Delete of the row menu; scope of the actions on a selection; the create popup; the list ordered and rebuilt at the tick.
- Change needed: SLATEDRIVER Ids with key (binding guid) on the row, its five buttons, the title text and the create button of the popup; a cpp-only wrapper on ToggleKeysAreaVisibility5; an FTest accessor to mPossessables. The check box of the popup saves the settings: leave it out. Needs the off-screen run.
- Tests unlocked: 24. Title driven (9), selection scope (4), create (3), keys area toggle (3), list (5).
- Source: AUD.

#### EPOS-DEFER-061 - Key areas driven (click, drag, key menus) and their tooltips

- Area: CinematicBoardWidgets.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SMetaKeysArea.cpp:191, :229, :337 (mouse handlers), :68 (Ctrl read from FSlateApplication), :45-60 (tooltips); SCinematicBoardSectionAnimations.cpp:900, :1042, :2518 (key classes, cpp-only); SCinematicBoardSectionCamera.cpp:328.
- Not testable today: A click on a meta key sets the time; press, move, release moves the key in one transaction; the key stays in the section range; Ctrl + drag shifts the later keys; right click opens the key menu; Delete removes the sub keys; tooltips.
- Change needed: SLATEDRIVER Ids with key on the camera transform area and on the animation transform / timeline / opacity areas; cpp-only wrappers for the protected tooltip functions. The Ctrl + drag tests may need the modifier read from the event (then mechanic for them).
- Tests unlocked: 20. Drag (10), key menus (4), tooltips (6).
- Source: AUD.

#### EPOS-DEFER-062 - Timeline keys widget: clamp of a dragged cut, last key not drawn

- Area: CinematicBoardWidgets.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionAnimations.cpp:1042 (class SCinematicBoardSectionAnimationTimelineKeys, cpp-only), :2045 (ComputeClampRangePreMoveDuringDrag), :2246 (ExcludeThumbnail), :2476 (ExcludeKey); SMetaKeysArea.cpp:316, :462.
- Not testable today: A cut cannot pass the previous cut nor the next one nor go before frame 0; the last timeline key is excluded from the drawing when it has a single sub key; the base clamp of SMetaKeysArea.
- Change needed: cpp-only wrappers (or the class declared in a private header) so a test sets the protected drag mode and calls the protected virtuals. Not verified: that the widget can be built without rendering.
- Tests unlocked: 9. Timeline clamp (5), ExcludeKey / ExcludeThumbnail (2), base clamp (2).
- Source: AUD.

#### EPOS-DEFER-063 - Camera title and tool bar of a board section

- Area: CinematicBoardWidgets.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionCamera.cpp:45 (class SCinematicBoardSectionCameraTitle, cpp-only; Construct :75), :290 (HandleTitleTextOnCommited), :562 (OnMouseButtonUp, SelectActor :588).
- Not testable today: The camera tool bar shows only for a hovered shot section; pilot / eject and snap disabled when the focused sequence is not the one of the section; the pilot button toggles; the title is renamed by Enter; a click on the row selects the section and the camera.
- Change needed: SLATEDRIVER Ids on the pilot and snap buttons and on the title text. A shot without camera reaches SelectActor with a null actor (:588, EPOS-BUG-167): to specify first.
- Tests unlocked: 7. 6 Driven and 1 Core (row selection).
- Suspected bugs on the path: EPOS-BUG-167.
- Source: AUD.

#### EPOS-DEFER-064 - Notes block of a board section: create button and refresh

- Area: CinematicBoardWidgets.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionNotes.cpp:313-318 (lambda CreateNote), :321 (lambda CanCreateNote, bound :331-332), :440, :471-473 (list emptied / refreshed); SCinematicBoardSectionNotes.h:48 (mNotes).
- Not testable today: The notes block is visible only for a shot section; the create button adds a note at the current frame and is disabled when a note cannot be created; the list is refreshed at the tick after a data change and emptied without inner movie scene. The 'Delete' entry is already Driven.
- Change needed: A SLATEDRIVER Id on the create-note button and an FTest accessor to mNotes; the created asset goes to the sandbox. Alternative: extract the lambdas into member functions (mechanic).
- Tests unlocked: 5. Block visibility; create button; create disabled; refresh at tick; emptied list.
- Source: P2 l.65; AUD.

#### EPOS-DEFER-065 - Thumbnails row: take and create-camera tool bars driven

- Area: CinematicBoardWidgets.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionThumbnails.cpp:292-340 (CanCreateCamera, CreateCameraWithAnimationOnClick), :394 (New Take), :645-650 and :742-747 (count spin box).
- Not testable today: The take button collapsed with one take and disabled in edition; the create-camera button and its popup; the count spin box of the insert menus.
- Change needed: SLATEDRIVER Ids on the '+' buttons, the count and duration spin boxes, the take button, the create-camera button and the create button of the popup. With these Ids the inserts of EPOS-DEFER-008 can also be driven instead of extracted. 'Disabled in edition' depends on EPOS-DEFER-009.
- Tests unlocked: 4. Take button collapsed with one take; take button disabled in edition; create-camera button; create popup.
- Source: AUD.

#### EPOS-DEFER-066 - Read access to the selection history for the tests of EposSequenceEditor

- Area: Tools (exported test access).
- Location: Source/EposEditor/EposTracksEditor/Public/Tools/EposSequenceTools.h:746 (mDirectBindingsSelectedHistory); exported wrappers Public/Tests/Access/EposTracksEditorTestAccess_Exported.h:29-35; callers Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1601 and Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:1236 (OnObjectSelectedMulti).
- Not testable today: The effect of OnObjectSelectedMulti of both customizations: the exported Copy / Reset / Restore wrappers give an opaque copy, no test reads it.
- Change needed: Add an exported reader next to the three existing ones (count of entries, last entry matches a binding and sequence id).
- Tests unlocked: 4. Estimate: the board customization records a selected camera; a selected animation actor; nothing for another actor; the shot customization records a selected camera.
- Source: S16 l.510, 513, 667-668, 677, 763, 850.

#### EPOS-DEFER-067 - Lock buttons of the board and single camera cut track editors

- Area: Track editors (exported test access).
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardTrackEditor.cpp:882 (OnLockBoardsClicked, ToggleCameraCutLock :896); Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutTrackEditor.cpp:627 (OnLockCameraClicked, ToggleCameraCutLock :641).
- Not testable today: From the integration tests: the lock buttons driving the viewport of a built storyboard. Inside the module: OnLockCameraClicked has no wrapper and no test.
- Change needed: An exported test function for OnLockBoardsClicked and a wrapper of OnLockCameraClicked in FSingleCameraCutTrackEditor::FTest.
- Tests unlocked: 3. Estimate: unlocking through the button gives the view back to the viewport; locking again cuts the viewport to the camera of the shot; the lock button of the camera cut track toggles the lock.
- Suspected bugs on the path: EPOS-BUG-333.
- Source: P2 l.90.

#### EPOS-DEFER-068 - Section interface of a board section for the integration tests

- Area: CinematicBoardTrack (exported test access).
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:1432 (BeginResizeSection), :1439 (ResizeSection).
- Not testable today: From EposSequenceEditor: a resize through the section interface propagated to the parents (inside the module the interface is tested on a single board).
- Change needed: One exported function returning the section interface of a board section for a Sequencer.
- Tests unlocked: 2. Estimate: a trailing-edge resize through the section interface lengthens the root board; its undo gives the length back.
- Source: P2 l.39.

#### EPOS-DEFER-069 - Note created on a board through the note track editor, from the integration tests

- Area: NoteTrack (exported test access).
- Location: Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteTrackEditor.cpp:275 (HandleAssetAdded), :559 (OnNoteTextCommited), :587 (OnNoteAssetSelected).
- Not testable today: From EposSequenceEditor: a note created on a board of a built storyboard through the track editor.
- Change needed: An exported function creating the note track editor of a Sequencer and forwarding to OnNoteTextCommited / OnNoteAssetSelected.
- Tests unlocked: 2. Estimate: a note typed on a board is an asset of the private folder of the storyboard; a note asset chosen on a board is played by that board.
- Source: P2 l.64.

#### EPOS-DEFER-070 - Minimum height of a board section is an unnamed literal

- Area: CinematicBoardTrack.
- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:350-367 (100.f at :353, 100 at :366).
- Not testable today: 'The section height is never below the minimum height': a test would restate the literal.
- Change needed: Name the literal as a constant of FCinematicBoardSection used at both lines.
- Tests unlocked: 1. SectionHeightIsNeverBelowTheMinimumHeight.
- Source: S15 l.84, 344, 662, 1005.

#### EPOS-DEFER-071 - Step literal of FindNextFreeAnimationLocation

- Area: Tools (animation).
- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Animation.cpp:57 (file-static, 'direction * 0.01f' at :82; wrapper :1264).
- Not testable today: Nothing new; existing tests copy the literal 0.01.
- Change needed: Name the step as a constant reachable through the CppOnly access header, or decide that 0.01 is a specified gap.
- Tests unlocked: 0. No new test; makes existing tests independent of a copied literal.
- Source: S15 l.752.

### EposSequenceEditor (11 entries, 61 tests)

#### EPOS-DEFER-072 - Main export dialog SExportStoryboardSettings

- Area: Export.
- Location: Source/EposEditor/EposSequenceEditor/Private/Export/ExportDialog.cpp:56 (enum EExportTab) and :62 (class SExportStoryboardSettings), both cpp-only; tab lambdas :141-157; dispatch :258-346.
- Not testable today: Full path, error, warning and CanExport come from the active tab only; the export button exports the active tab and closes the window; Escape closes; the tab check boxes switch the settings widget; un-checking a tile excludes it.
- Change needed: cpp-only wrappers or the class moved to a private header, a nested class FTest, SLATEDRIVER Ids on the two tab check boxes, the export button and the tile check box. Depends on EPOS-BUG-083. The tests which export need -RenderOffScreen.
- Tests unlocked: 10. Logic (6) and driven (4).
- Suspected bugs on the path: EPOS-BUG-083.
- Source: AUD.

#### EPOS-DEFER-073 - Image sequence export dialog and tile texts

- Area: Export (image sequence).
- Location: Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/SImageSequenceExportDialog.h:46, :48, :63 (mPanelItemsList); .cpp:57 (Construct, ImageSize written :69-70), :168 (GlobalSettingsChanged, SaveConfig :170), :188 (MakePanelItems); Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/SExportPanelTileView.cpp:63-85, :213 (GetTooltipText).
- Not testable today: The panel items mirror the converter result; a mark setting or the view mode rebuilds the list while path / pattern do not; only checked items are exported; tooltip and source label of a tile.
- Change needed: Nested class FTest on SExportImageSequenceSettings and on SPanelTileView. Construct writes the settings object and GlobalSettingsChanged saves: guard both, else the save must be separated (mechanic). MakePanelItems renders a thumbnail per panel.
- Tests unlocked: 10. Dialog panels (5) and tile texts (5).
- Suspected bugs on the path: EPOS-BUG-100, EPOS-BUG-101.
- Source: S16 l.1118; AUD.

#### EPOS-DEFER-074 - Setup / CleanUp / OnSequencerChanged observables and pan / zoom / rotate gestures

- Area: StoryboardViewport.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:3011 (Setup), :3036 (CleanUp), :3045 (OnSequencerChanged), :2835 (OnPreviewMouseButtonDown; modifiers and held key read :2837-2838; zoom condition :2919); SStoryboardLevelViewport.h:364, :390, :411 (mInputProcessor).
- Not testable today: The content of the transport and time range boxes after Setup / CleanUp, the interface given to the proxy, and the gestures started by a mouse press with the held key. The caller wrappers exist; the observables are missing.
- Change needed: Add to SStoryboardLevelViewport::FTest: GetTransportControlsContainer, GetTimeRangeContainer, GetTypeInterfaceProxy, GetInputProcessor. Only a chord without modifier is testable (the modifiers come from FSlateApplication).
- Tests unlocked: 10. Setup fills the transport controls box; the time range box; CleanUp empties them; OnSequencerChanged gives the proxy the interface of the Sequencer (4). Gestures (6): left drag pans; right drag zooms around the press point; a drag around the center rotates; button up ends the gesture; no key held, press not handled; rotation gesture end. The gestures wait for EPOS-BUG-125 / 126.
- Suspected bugs on the path: EPOS-BUG-125, EPOS-BUG-126.
- Source: S16 l.809-810; AUD.

#### EPOS-DEFER-075 - File-static helpers of SceneRenderer.cpp

- Area: Export.
- Location: Source/EposEditor/EposSequenceEditor/Private/Export/SceneRenderer.cpp:109 (GetFirstCamera), :145 (FindCameraCutComponentRecursive), :179 (GetViewCamera), :211 (CalculateConstraintSize), :236 (ensure without camera).
- Not testable today: Constraint size (same ratio, pillar-box, letter-box) and the camera chosen for a frame.
- Change needed: cpp-only wrappers at the bottom of SceneRenderer.cpp.
- Tests unlocked: 8. Constraint size (3) and camera selection (5).
- Source: AUD.

#### EPOS-DEFER-076 - Actor picking mode: animation actors hidden, picker button

- Area: StoryboardViewport.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:2381 (OnPickEditorModeChanged), :2402 / :2419 (HideAllActors / ShowAllActors), :611 (class SStoryboardInteractiveActorPicker, cpp-only), :1078; SStoryboardLevelViewport.h:403 (mStartStoryboardActorPicking).
- Not testable today: Entering the picking mode started by the storyboard button hides the visible animation actors and leaving it shows them again; a click on the button starts the picking, a second click or Escape ends it.
- Change needed: An FTest setter of mStartStoryboardActorPicking and an entry to OnPickEditorModeChanged; a SLATEDRIVER Id on the picker button. Entering a global editor mode in a headless session is not proven.
- Tests unlocked: 6. Mode hide (4) and picker button (2).
- Suspected bugs on the path: EPOS-BUG-127.
- Source: S16 l.130, 694-695, 1119, 1167; AUD.

#### EPOS-DEFER-077 - SRenderOptions accept / cancel rules

- Area: Render.
- Location: Source/EposEditor/EposSequenceEditor/Private/Render/SRenderOptions.h:47 (OnKeyDown), :55-57 (OnPrimaryConfigSelected / DoubleClicked / EnterPressed), :59 (EncoderSettingsVisibility), :66 (mIsExecutablePathValid); SRenderOptions.cpp:523 (Construct), :216, :237 (ExecProcess), :655 (config file write in the post-change notification).
- Not testable today: Selecting a config stores it but stays canceled; double click or Enter accepts; accept refused with an invalid executable; Enter with an empty selection does nothing; Escape cancels.
- Change needed: A nested class FTest for the private handlers and a setter of mIsExecutablePathValid. Each test must guard the engine encoder settings with an empty ExecutablePath; else the process runner must be injected (then mechanic). An edition of the encoder fields must never be driven: it writes the default config file.
- Tests unlocked: 5. The five rules above.
- Source: S16 l.102, 337, 685, 1118; AUD.

#### EPOS-DEFER-078 - SStoryboardPreviewViewport (class defined in the .cpp)

- Area: StoryboardViewport.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:757 (class), :790 (ApplySettings, visibility :799), :841-843 (tool bar entries), GetBorderVisibility bound :1648.
- Not testable today: ApplySettings (camera bounds visibility from bDisplayCameraBounds), GetBorderVisibility, and the tool bar of the preview viewport.
- Change needed: cpp-only wrappers at the end of the file (as CallAddOverlayOptionsEntry), or the class moved to a private header with a nested class FTest. A live viewport from the real toolkit fixture is needed.
- Tests unlocked: 3. Bounds collapsed when the setting is off; border Visible becomes HitTestInvisible; the tool bar holds the three storyboard entries.
- Source: S16 l.129, 694, 1119.

#### EPOS-DEFER-079 - FImportImageSequenceOptionsCustomization tooltip and edit struct

- Area: Import.
- Location: Source/EposEditor/EposSequenceEditor/Private/Import/ImportImageSequenceSettingsCustomization.cpp:26 (GetTooltipText reads mOptions, set only at :51); .h:35 (mOptions), :42 (class FTest).
- Not testable today: The tooltip of the pattern: the function dereferences the private mOptions, not set in a fresh instance.
- Change needed: Add to the nested class FTest a wrapper returning the mOptions member by reference.
- Tests unlocked: 3. The tooltip names the board, shot, panel and duration keywords; GetEditStruct gives the options struct of a handle (needs only a property row generator). Once EPOS-BUG-512 is decided: GetTooltipText on an instance whose CustomizeChildren was never called returns without dereferencing mOptions (null in an instance made by MakeInstance: crash today; result to decide: keyword text or empty text). This third test needs no further exposure (FTest::GetTooltipText exists).
- Suspected bugs on the path: EPOS-BUG-512.
- Source: S16 l.97, 322, 324, 783.

#### EPOS-DEFER-080 - 'No Notes' pane of SNotesInViewport

- Area: StoryboardViewport.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SNotes.cpp:26 (Construct, SWidgetSwitcher :30, WidgetIndex lambda :31); SNotes.h:19.
- Not testable today: Which pane the switcher shows: the switcher is not kept in a member.
- Change needed: Keep the switcher in a member and add an FTest wrapper returning it. Alternative without production change, not proven: walk the children of the widget.
- Tests unlocked: 2. List shown with notes; 'No Notes' shown without note.
- Source: S16 l.354, 793.

#### EPOS-DEFER-081 - Tool bar buttons 'Film Overlay Options' and 'Viewport Display Settings' on the real viewport

- Area: StoryboardViewport.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:157 (AddSubMenu 'OverlayOptions') and :211 (AddSubMenu 'StoryboardViewportDisplaySettings').
- Not testable today: Finding the two buttons on the real viewport: sub-menus shown at top level only carry an index tag (observed by the driven step, not re-checked).
- Change needed: Give each tool menu entry a stable locator. To try first without change: FindToolBarComboButtonWithLabel on the two labels.
- Tests unlocked: 2. A click on each button of the real tool bar opens its menu.
- Source: S16 l.1102, 1112.

#### EPOS-DEFER-082 - Arrow of the rotation and zoom preset combo buttons

- Area: StoryboardViewport.
- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:1841 (rotation SComboButton), :1893 (zoom SComboButton).
- Not testable today: A click on the arrow of the two combo buttons: the Ids RotationBox / ZoomBox are on the spin boxes.
- Change needed: Two Ids in the SLATEDRIVER_IDS block and AddMetaData on the two combo buttons. The Core tests of the menus need nothing, see EPOS-DEFER-279.
- Tests unlocked: 2. A click on a rotation preset sets the rotation; a click on a zoom preset sets the zoom.
- Source: S16 l.1166.

## Blocked by a suspected bug

Nothing but the decision on the bug is missing, unless the row says so. The ids were checked in EposSuspectedBugs.md. Some ids are the same text twice in that file (351 / 356, 354 / 359, 360 / 362, 364 / 369, 365 / 370, 368 / 373, 374 / 381, 405 / 410, 406 / 411, 428 / 432, 429 / 433, 430 / 434, 444 / 450, 446 / 448, 453 / 458, 454 / 459, 455 / 460, 456 / 462, 469 / 473, 472 / 478); 365 / 370 and 374 / 381 describe one behavior. A bug named in several rows is counted once, in the row which describes its behavior. The counts are estimates. The last rows of each table come from the check of the whole bug list: when such a row also needs a mechanic change or a light exposure, the row says so. The other ids which are the same text twice are listed in 'Suspected bugs holding no deferred test'.

### EposActors (3 entries, 10 tests)

| Entry | Area | Bug ids | Tests unlocked | Behaviors |
|---|---|---|---|---|
| EPOS-DEFER-083 | UScalingComponent::ComputeTextureSize and scale with a safe margin | EPOS-BUG-004, EPOS-BUG-005, EPOS-BUG-194 | 4 | View height 0; height not validated; fractional width; depth (Z) of the scale with a margin (also the scale of a spawned animation actor). Location: Source/Epos/EposActors/Private/ScalingComponent.cpp:22-51. |
| EPOS-DEFER-084 | APlaneActor::PostLoad: migration of the deprecated scaling | EPOS-BUG-001 | 3 | Legacy values migrate into one created component; nothing is created with both sentinels; a plane keeps its values after save and reload. A wrapper on PostLoad is also needed. Location: Source/Epos/EposActors/Private/PlaneActor.cpp:31-66. |
| EPOS-DEFER-085 | ActorHelpers::ComputeSizeOfCameraView with degenerate inputs | EPOS-BUG-002, EPOS-BUG-003 | 3 | Null camera; aspect ratio 0; field of view 0 or negative. Location: Source/Epos/EposActors/Private/ActorHelpers.cpp:13-54. |

### EposSequence (16 entries, 45 tests)

| Entry | Area | Bug ids | Tests unlocked | Behaviors |
|---|---|---|---|---|
| EPOS-DEFER-086 | Other behaviors of EposSequence | EPOS-BUG-011, EPOS-BUG-015, EPOS-BUG-019, EPOS-BUG-020, EPOS-BUG-022, EPOS-BUG-023, EPOS-BUG-195, EPOS-BUG-214 | 8 | Estimate, one per bug: display name without registered formatter; material track of a binding without resolved object; order of the camera transform times over several channels; opacity channels outside the editor (needs a runtime test even once decided); registry tags without movie scene; Resize with two camera cut sections; whether a board accepts a plane actor; ConvertToOpacityKey on a channel which is not a float channel. |
| EPOS-DEFER-087 | Spawned lookups and child binding search | EPOS-BUG-016, EPOS-BUG-017, EPOS-BUG-150, EPOS-BUG-213 | 6 | Estimate: section overload with a sequence id which does not hold the section (017); which camera wins and order of the animations with several spawnables (213: 2); lookups with a null sequence (150); parent which is not a possessable and two children holding the track (016: 2). Location: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:61-112, :297-556, :944-985. |
| EPOS-DEFER-088 | BoardHelpers: sequence used several times, cycle, unsorted sections | EPOS-BUG-012, EPOS-BUG-013, EPOS-BUG-014 | 5 | Two parents; two sections of one board; cycle guard; unsorted sections; board asset without movie scene. Location: Source/Epos/EposSequence/Private/Board/BoardHelpers.cpp:22-129. |
| EPOS-DEFER-089 | GetNotesRecursive without player | EPOS-BUG-018, EPOS-BUG-207, EPOS-BUG-208 | 4 | Shortened shot and start offset (207: 2); inactive note section and inactive board section (018 / 208: 2). Location: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:714-792. |
| EPOS-DEFER-090 | UShotSequence::GetAssetRegistryTags counts | EPOS-BUG-010 | 2 | Exact Animations count and Actors count (both counters start at 10). Location: Source/Epos/EposSequence/Private/Shot/ShotSequence.cpp:569-603. |
| EPOS-DEFER-091 | GetCameraTransformTimesRecursive with sibling nested boards | EPOS-BUG-009 | 2 | Default frames with two sibling nested boards; a shot followed by a nested board. Location: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:1458-1505. |
| EPOS-DEFER-092 | UShotSequence::PostLoad: containers emptied with several entries | EPOS-BUG-008 | 1 | The removal loops remove from the array they iterate. The 4 other PostLoad tests are not blocked, see EPOS-DEFER-253. Location: Source/Epos/EposSequence/Private/Shot/ShotSequence.cpp:74-180. |
| EPOS-DEFER-093 | GetAllAnimationCutTimes with two animations cut on the same frame | EPOS-BUG-216 | 1 | One time returned (or two, as decided), and so the Has / Goto tools with such cuts. Location: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:1041-1073. |
| EPOS-DEFER-094 | Resize of a board and of its parents: start of the playback range, shot without track, start offset | EPOS-BUG-196, EPOS-BUG-202, EPOS-BUG-203 | 3 | Playback range of a board whose first section does not start at the frame 0 (196: today [0, span) instead of [start, end)); resize of the parents started from a shot which has neither a board track nor a camera cut track (202: today the function returns before the parent section and the parent boards); playback range given to the child of a section playing its sequence from a start offset (203: today [0, size), outside the part the section plays). EPOS-DEFER-088 holds the unsorted sections (EPOS-BUG-014) only. Source: HDR (Integration.ResizePropagation, Integration.InsertBoardsAndShots). Location: Source/Epos/EposSequence/Private/Board/BoardSequence.cpp:484-494; Source/Epos/EposSequence/Private/Board/BoardHelpers.cpp:108-125, :129-156 (return :148). |
| EPOS-DEFER-095 | UShotSequence::Resize: section which does not cover the shot exactly | EPOS-BUG-198 | 2 | A timeline or visibility section starting at 0 but trimmed by one frame, after a Resize (stretched or left, as the rule decided: 'covers the whole shot' or 'ends at the end of the shot'); a section of a shot whose playback range is still the empty default, after a Resize. The exact cover and a much shorter section are asserted today (ShotSequence.ResizeStretchesVisibilitySectionCoveringShot, ResizeStretchesTimelineSectionCoveringShot, ResizeKeepsShorterSection, which may have to change with the decision). Location: Source/Epos/EposSequence/Private/Shot/ShotSequence.cpp:684-692 (strict equality at :689). |
| EPOS-DEFER-096 | FindOrAddBinding when the binding reference cannot be built | EPOS-BUG-201 | 1 | When the binding reference of a new object cannot be built, FindOrAddBinding leaves no possessable without reference in the movie scene (possessable removed and invalid guid returned, or as decided). The bug must be decided AND a mechanic change done: the construction of the locator must be replaceable to force the case (no input giving an empty locator for an object of the editor world was found by reading). The half 'a null context adds no reference' is asserted today (ShotSequence.BindPossessableObjectIgnoresNullContext). Location: Source/Epos/EposSequence/Private/Shot/ShotSequence.cpp:199-205 (BindPossessableObject), :441 (AddPossessable), :456 (BindPossessableObject called by FindOrAddBinding); Source/Epos/EposSequence/Private/Shot/ShotSequenceBindingReference.cpp:11-18. |
| EPOS-DEFER-097 | BoardHelpers: ResizeChildSequence and FindParentSectionOfSequence with unsupported inputs | EPOS-BUG-204, EPOS-BUG-212 | 2 | ResizeChildSequence given a section whose outer is not an Epos sequence is ignored like the other unsupported cases (no abort, the played sequence keeps its range) (204: 1). FindParentSectionOfSequence given a parent sequence without movie scene returns null (212: 1). Fatal check() and null dereference today. The two unchecked casts of 212 cannot be reached (the board track only keeps board sections): not counted. Location: Source/Epos/EposSequence/Private/Board/BoardHelpers.cpp:110-111 (check at :111, quiet returns at :113-119); Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:1495-1499 (cast :1497, dereference :1499); Source/Epos/EposSequence/Private/Board/BoardHelpers.cpp:86 (GetMovieScene() dereferenced), :92-93 (cast dereferenced). |
| EPOS-DEFER-098 | GetIntermediateTime( Root ) of a player whose root has no sub-sequence | EPOS-BUG-206 | 1 | GetIntermediateTime( Root ) of a player whose root sequence has no sub-sequence (a shot opened as root: no hierarchy kept by the engine) returns the global time given, not an empty FQualifiedFrameTime. The premise (no hierarchy kept by the engine for a flat root) is deduced by reading, not reproduced. Location: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:629-646 (null hierarchy test at :633-634 before the Root test at :636-637). |
| EPOS-DEFER-099 | Recursive camera / animation binding lookups when nothing is found | EPOS-BUG-211 | 2 | GetCameraBindingRecursive at a frame under no section (or in a gap of a nested board) sets the output sequence and sequence id to a defined 'nothing' value (null / invalid, as decided); the same for GetAnimationBindingsRecursive. The existing tests assert the found case only. Null output pointers are a caller error: not counted. Location: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:235-263 (outputs written at :246-247, untouched returns at :240-241 and :262) and :365-388 (outputs written at :375-376, untouched returns at :369-370 and :387). |
| EPOS-DEFER-100 | Invalid guid given to FindAnimationAttachTrackAndSections and to the detach tools | EPOS-BUG-253 | 3 | With an invalid FGuid: FindAnimationAttachTrackAndSections returns an empty result; ShotSequenceTools::CanDetachAnimation returns false; ShotSequenceTools::DetachAnimation does nothing (today UMovieScene::FindTrack asserts check( ObjectGuid.IsValid() ), 5.9 engine MovieScene.cpp:1209). Fatal engine assert today (UMovieScene::FindTrack); the existing tests use valid guids. The two tool tests are hosted with the tools of EposTracksEditor. Location: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:916 (FindAnimationAttachTrackAndSections :908); callers Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Animation.cpp:609 (CanDetachAnimation :604), :720 (DetachAnimation :712). |
| EPOS-DEFER-101 | Spawned lookups for a binding resolving to several objects | EPOS-BUG-254, EPOS-BUG-256 | 2 | GetCameraSpawned for a binding resolving to several objects whose first one is not a camera: returns the camera, like GetCameraSpawnedOrTemplate (today null, only weakObjects[0] is cast) (254: 1). Count returned by GetAnimationSpawned and by GetAnimationSpawnedOrTemplate for a binding resolving twice to the same actor: the same in both, once the wanted rule (duplicates kept or not) is chosen (256: 1). The case is built by two BindPossessableObject calls with one guid; not verified by a run. Location: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:334-336 (GetCameraSpawned :327) versus :350-358 (GetCameraSpawnedOrTemplate :343); Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:529 (GetAnimationSpawned :507, Add) versus :550 (GetAnimationSpawnedOrTemplate :537, AddUnique). |

### EposTracks (16 entries, 53 tests)

| Entry | Area | Bug ids | Tests unlocked | Behaviors |
|---|---|---|---|---|
| EPOS-DEFER-102 | Other behaviors of EposTracks | EPOS-BUG-027, EPOS-BUG-030, EPOS-BUG-031, EPOS-BUG-032, EPOS-BUG-033, EPOS-BUG-034, EPOS-BUG-036, EPOS-BUG-037, EPOS-BUG-225, EPOS-BUG-240, EPOS-BUG-241, EPOS-BUG-242, EPOS-BUG-243, EPOS-BUG-249 | 11 | Estimate, one per behavior: range of a locked camera cut section (027); sequence added before a first section not starting at 0 (030); add inside a gap and move on an unsorted track (031); previous section which is not a board section (032); keys-area visibility of a locked section (033); a move which never receives its release (034); a track-instance input which is not a camera cut section (036, needs EPOS-DEFER-003); take added on load (037); upper limit of the leading edge (225); sections with an open bound (no bug id, S15 l.319); RemoveSectionAt of the note track with a bad index (240). Not counted: 241 (comments only), 242 (function without caller), 243 (note track changed without Modify, to decide with EPOS-BUG-233, see EPOS-DEFER-106), 249 (counted in EPOS-DEFER-123). |
| EPOS-DEFER-103 | FCameraCutViewportPreviewer (blend preview) | EPOS-BUG-035 | 8 | Target priority, idempotent toggle, client list changes, dormant after teardown, cinematic control filter, lerp, post-process weights, ensure fallbacks. Only if blending is re-enabled; the header must then be exported. Location: Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutViewportPreviewer.cpp:112-125. |
| EPOS-DEFER-104 | Board section: SectionRange edited as a property | EPOS-BUG-024, EPOS-BUG-025, EPOS-BUG-026 | 7 | Trailing bound; leading bound of the first section; of another section; translated range; both bounds with a new size; undo of a property edit; duration after a leading-edge drag. Location: Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardSection.cpp:29-86. |
| EPOS-DEFER-105 | Board track add / remove / move / resize next to a locked section | EPOS-BUG-219, EPOS-BUG-221, EPOS-BUG-227, EPOS-BUG-236 | 4 | Add next to a locked follower; resize next to a locked neighbour; remove before a locked follower; drag across a locked section. |
| EPOS-DEFER-106 | Resize propagation to the parents and move state machine | EPOS-BUG-031, EPOS-BUG-220, EPOS-BUG-221, EPOS-BUG-224, EPOS-BUG-233, EPOS-BUG-235, EPOS-BUG-288, EPOS-BUG-289, EPOS-BUG-527 | 5 | Estimate: a leading-edge resize propagates to the root; a moved section keeps the length of its board; the undo of a take switch gives its length back to the root; removing the last section of an inner board shortens the root (the propagation half of EPOS-BUG-527); the playback range of the emptied board itself is the decided one (527: 1, today its previous range is kept; fixture of Integration.ResizePropagation.RemovedShotShortensTheRootBoard). Location: Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardTrack.cpp:223-273; Source/Epos/EposSequence/Private/Board/BoardSequence.cpp:500-507; Source/Epos/EposSequence/Private/Board/BoardHelpers.cpp:152-185. |
| EPOS-DEFER-107 | Fatal check() on inputs reachable through the public API | EPOS-BUG-028, EPOS-BUG-029, EPOS-BUG-239 | 3 | First sequence added to an empty board track without duration; camera cut asked after the end of the playback range; note added with a negative duration. |
| EPOS-DEFER-108 | PostInitProperties overwrites the arrange mode of the track | EPOS-BUG-229 | 1 | A track set to Manually then duplicated is still Manually. Location: Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardTrack.cpp:33-46. |
| EPOS-DEFER-109 | AddSequenceOnRow on an explicit row already taken: undo | EPOS-BUG-234 | 1 | In the 'Manually' arrange mode, the sections pushed to another row get their row back after the undo. Reached only by a direct call of AddSequenceOnRow: the callers passing a row are commented out (not verified against the code). Source: HDR (Integration.CrossModuleUndo). Location: Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardTrack.cpp:55-75 (engine call :61). |
| EPOS-DEFER-110 | Takes of a section playing a board | EPOS-BUG-237 | 1 | Take count of a section playing a board, after creation and after load: a section created now holds the board as first take, an old section loaded without take gets none (PostLoad adds a take for a ShotSequence only). One test once the wanted rule is chosen. Source: HDR (Integration.CloneAndTakes). Location: Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardSection.cpp:95-123; Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardTrack.cpp:65-66. |
| EPOS-DEFER-111 | GetShiftInfo on a section of 1 tick | EPOS-BUG-218 | 1 | GetShiftInfo asked at the only frame of a section of 1 tick: the new range starts at the start of the section (as the comment says) or after it (as the code does), as decided. The existing tests pin the halves on sections of several frames. The 'cannot split' branch is unreachable: no test. Location: Source/Epos/EposTracks/Private/Helpers/SectionsHelpersShift.cpp:42-50 (unreachable branch), :52-59 (first half) and :68-72 (second half). |
| EPOS-DEFER-112 | GetValidRangeLeading / GetValidRangeTrailing: unsorted array, null section | EPOS-BUG-226, EPOS-BUG-228 | 4 | GetValidRangeLeading with an array not sorted by time: the lower limit comes from the section which is previous in time (not the array neighbour); the start is forced to 0 for the section which is first in time (not the one at index 0) (226: 2). GetValidRangeLeading given a null section returns an empty range without dereferencing it; the same for GetValidRangeTrailing (228: 2). 228: crash today; if the decision is 'caller contract', no test. Location: Source/Epos/EposTracks/Private/Helpers/SectionsHelpersResize.cpp:26-35 (array neighbour :26-32, index 0 forced to 0 :34-35; sort of FixupConsecutiveSections at :69); Source/Epos/EposTracks/Private/Helpers/SectionsHelpersResize.cpp:17-19 (GetValidRangeLeading, dereference :19) and :44-46 (GetValidRangeTrailing, dereference :46). |
| EPOS-DEFER-113 | UMovieSceneCinematicBoardTrack::RemoveSectionAt with an index outside the sections | EPOS-BUG-230 | 1 | RemoveSectionAt called on a UMovieSceneCinematicBoardTrack pointer with an index outside the sections removes nothing and does not assert (today Sections[iSectionIndex] at :128 is a fatal range check). The engine wrapper guards the index, the override does not. The unused local of the bug gives no test. Location: Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardTrack.cpp:126-139 (Sections[iSectionIndex] at :128; public override declared at Source/Epos/EposTracks/Public/CinematicBoardTrack/MovieSceneCinematicBoardTrack.h:53). |
| EPOS-DEFER-114 | ArrangeSections in OnTwoRowsShifted from a negative row | EPOS-BUG-232 | 1 | ArrangeSections in OnTwoRowsShifted when the first section in time has a negative row index: the sections end on rows 0 and 1 (today ( start + i ) % 2 gives -1 / 0). A test can build the case (SetRowIndex accepts a negative value); whether production can produce a negative row is the point to decide. Location: Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardTrack.cpp:369-378 (start read at :371, modulo at :377). |
| EPOS-DEFER-115 | Resize of a board section whose outer is not a track | EPOS-BUG-238 | 2 | ResizeLeadingEdge on a board section whose outer is not a track does nothing (today IsResizableLeadingEdge dereferences a null GetTypedOuter<UMovieSceneTrack>() at :240); ResizeTrailingEdge on such a section does nothing (today IsResizableTrailingEdge passes, then the null GetTypedOuter<UMovieScene>() is dereferenced at :215). Crash today; no existing test builds a section outside a track. Location: Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardSection.cpp:239-240 (IsResizableLeadingEdge, null track), :196-198 (ResizeLeadingEdge), :214-216 (ResizeTrailingEdge, null movie scene at :215); also :308 (GuessStartMoving). |
| EPOS-DEFER-116 | Single camera cut track: the replaced section is not notified as removed | EPOS-BUG-244 | 1 | When a cut replaces the existing section, the replaced section is notified as removed from the track (UMovieSceneSection::OnRemovedFromTrackEvent fires for it), as the engine UMovieSceneTrack::RemoveSection does (5.9 engine MovieSceneTrack.cpp:127-132, broadcast at MovieSceneSection.cpp:166-176). Observable through the static engine event; not verified by a run. Location: Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.cpp:84-95 (Sections.RemoveAt( 0 ) at :89; caller :64). |
| EPOS-DEFER-117 | Camera cut editor handler: aspect ratio and viewport type not given back | EPOS-BUG-530 | 2 | After the lock is removed, the viewport client has the aspect ratio it had before the cut; a viewport client which was not perspective gets its viewport type back. Same code as the engine handler, so possibly accepted: to decide. Fixture of the Integration.EvaluationAndCameraPiloting tests; the viewport type case with a viewport client without widget was not tried. Location: Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutEditorHandler.cpp:202-266 (SetCameraCut, viewports loop :236-258), :353-361 (ViewportClient.AspectRatio written), :363-370 (SetViewportType( LVT_Perspective ) :368), :32-39 (CachePreAnimatedValue: location and rotation only), :41-89 (RestorePreAnimatedValue: location, rotation, FOV). |

### EposNamingConvention (3 entries, 15 tests)

| Entry | Area | Bug ids | Tests unlocked | Behaviors |
|---|---|---|---|---|
| EPOS-DEFER-118 | Other behaviors of EposNamingConvention / EposPattern | EPOS-BUG-045, EPOS-BUG-046, EPOS-BUG-048, EPOS-BUG-052, EPOS-BUG-250, EPOS-BUG-251, EPOS-BUG-252 | 9 | Parent paths of the animations; hierarchy read by the shots; {season} / {episode} when not a serie; keyword used twice, unbalanced brace, case of the keywords (052: 3); folder chosen on a tie; camera of a shot opened as root; index of the root board. |
| EPOS-DEFER-119 | GenerateTakeAssetPathName: highest take index | EPOS-BUG-038, EPOS-BUG-039 | 3 | Takes stored as 3, 1, 2; shot index 1 with takes 1 and 2; section which is not a board section. Location: Source/EposEditor/EposNamingConvention/Private/NamingConvention.cpp:1090-1177. |
| EPOS-DEFER-120 | Camera / animation actor names with unusual patterns | EPOS-BUG-040, EPOS-BUG-041, EPOS-BUG-042 | 3 | Pattern without index keyword (endless loop today); regex characters in the pattern; index with another number of digits. 6 if both functions are asserted. Location: Source/EposEditor/EposNamingConvention/Private/NamingConvention.cpp:349-539. |

### EposTracksEditor (49 entries, 185 tests)

| Entry | Area | Bug ids | Tests unlocked | Behaviors |
|---|---|---|---|---|
| EPOS-DEFER-121 | ToolsBoard / ToolsTake: clone, insert, takes | EPOS-BUG-043, EPOS-BUG-138, EPOS-BUG-147, EPOS-BUG-154, EPOS-BUG-251, EPOS-BUG-258, EPOS-BUG-259, EPOS-BUG-260, EPOS-BUG-262, EPOS-BUG-288, EPOS-BUG-289, EPOS-BUG-326, EPOS-BUG-344, EPOS-BUG-356 | 18 | Estimate: shared animation cloned once and several animations (138: 2); iEmptyDrawings (154); read-only board refuses InsertBoard / InsertShot / CloneSection (147: 3); insert with a shot focused, by the tools and by the library (043 / 262: 2); playback range with another tick resolution (260); label and folder of the cloned camera (251: 2); shot without camera (258); camera not spawned (344); undo of a clone and of a created take (288 / 289 / 326: 2); clone and take in a board which is not the focused one (259 / 356: 2); a cloned shot keeps its content after reload. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Board.cpp:607-1206; EposSequenceTools_Take.cpp:38-140. |
| EPOS-DEFER-122 | Single camera cut track editor and section | EPOS-BUG-178, EPOS-BUG-184, EPOS-BUG-185, EPOS-BUG-186, EPOS-BUG-188, EPOS-BUG-192, EPOS-BUG-215, EPOS-BUG-246, EPOS-BUG-247, EPOS-BUG-316 | 11 | Estimate: no thumbnail key without camera binding (215); start of the previewed drop range and of a cut added later (316 / 246: 2); SupportsSequence without sequence (178); read-only movie scene, by drop and by picked binding (184: 2); level sequences (185, 247: 2); drop holding actors without camera (186); trailing resize at frame 0 (188); chord of the lock command (192). Location: Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutTrackEditor.cpp:276-661. |
| EPOS-DEFER-123 | Note track editor | EPOS-BUG-178, EPOS-BUG-179, EPOS-BUG-180, EPOS-BUG-181, EPOS-BUG-182, EPOS-BUG-183, EPOS-BUG-249, EPOS-BUG-312, EPOS-BUG-345 | 10 | Estimate: range of the new note section and of the drop (312); SupportsSequence( nullptr ) (178); OnDrop without track (179); note not created (180); HandleAssetAdded on a read-only sequence (181); null paths of SNoteSectionContent (182, 183: 2); note dropped on a taken row (249); new section selected after Enter and after a picked note (345: 2). Location: Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteTrackEditor.cpp:117-612. |
| EPOS-DEFER-124 | ToolsAnimation / ToolsCommon | EPOS-BUG-137, EPOS-BUG-141, EPOS-BUG-142, EPOS-BUG-143, EPOS-BUG-149, EPOS-BUG-293 | 9 | Estimate: actor selected after a creation and history after a closed Sequencer (149: 2); DeleteAnimation with several bindings (137: 2); visibility / toggle / detach on a binding resolving to no actor (142: 3); SortBindings with a stale guid (141); history entry under a nested board (293). The spawn failure of 143 cannot be provoked. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Animation.cpp; EposSequenceTools.cpp:189-417. |
| EPOS-DEFER-125 | Frame overloads of BoardSequenceTools on a nested board | EPOS-BUG-148, EPOS-BUG-267 | 8 | Estimate, one per overload family: cut create, cut goto, animation create, detach, delete, visibility, camera, opacity. EPOS-BUG-267 (BoardSequenceTools::StopPilotingCamera forwards a nested board to the Shot tool) is of the camera family: no extra test, nothing differs today unless the board itself possesses the camera. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_AnimationCut.cpp:122; _Camera.cpp:44, :441, :972; _Animation.cpp:351, :662, :803, :1032; _Opacity.cpp:110. |
| EPOS-DEFER-126 | MetaChannel Build / Move edge cases | EPOS-BUG-155, EPOS-BUG-156, EPOS-BUG-157, EPOS-BUG-158 | 8 | Estimate: Build called twice (155); colliding averages and key near two groups (156: 2); Move on an empty channel and with an empty range (157: 2); upper clamp with offset keys, sub-frame times, snap with a clamp range (158: 3). Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/MetaChannelProxy.cpp:59-521. |
| EPOS-DEFER-127 | ToolsCamera | EPOS-BUG-145, EPOS-BUG-265, EPOS-BUG-266, EPOS-BUG-272, EPOS-BUG-273, EPOS-BUG-291 | 7 | Estimate: channel default after a second snap (272); DeleteCameraKey with an invalid handle (145); crop / overscan of a spawned camera (266); undo of StopPilotingCamera (273); EjectAnyActor (291); camera created with the time outside the section and editor selection after CreateCamera (265: 2). Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp; EposSequenceTools.cpp:52-58, :641, :663. |
| EPOS-DEFER-128 | Goto previous / next animation cut and camera position on a root shot | EPOS-BUG-139 | 6 | Previous cut; next cut; no move on the first cut; no move on the last cut; previous camera position; next camera position. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_AnimationCut.cpp:361, :430; EposSequenceTools_Camera.cpp:1113, :1192. |
| EPOS-DEFER-129 | ToolsNote | EPOS-BUG-017, EPOS-BUG-208, EPOS-BUG-209, EPOS-BUG-278, EPOS-BUG-279, EPOS-BUG-282 | 6 | Estimate, one per bug: one note track per note or reuse (282); frame given to CreateNote (278); inactive sections in GetAllNotes (208); sequence without movie scene (209); inner sequence not found (017); empty transaction (279). Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Note.cpp:23-143. |
| EPOS-DEFER-130 | LighttableTools and SectionHelpersConvert | EPOS-BUG-140, EPOS-BUG-295, EPOS-BUG-296, EPOS-BUG-297 | 6 | GetState / IsOn / IsOff with a section without animation (140: 3); Deactivate on a root shot (295); with a sequence which is not an Epos sequence (296); FrameToSecond with a null section (297). Location: Source/EposEditor/EposTracksEditor/Private/Tools/LighttableTools.cpp:93-263; Source/EposEditor/EposTracksEditor/Private/Helpers/SectionHelpersConvert.cpp:13-19. |
| EPOS-DEFER-131 | Board track editor / board section | EPOS-BUG-029, EPOS-BUG-162, EPOS-BUG-164, EPOS-BUG-165 | 6 | Estimate: SupportsSequence without focused sequence and with a subclass (165: 2); row height written by GetSectionHeight (162); insert commands on an empty board track (029: 2); display name of a section which is not a board section (164). The timeline thumbnails (159 / 160) also need rendering, see EPOS-DEFER-012. Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardTrackEditor.cpp:294, :454, :756-762. |
| EPOS-DEFER-132 | ToolsOpacity | EPOS-BUG-145, EPOS-BUG-217, EPOS-BUG-285 | 5 | Estimate: DeleteOpacity / SetOpacity with one invalid entry (145: 2); first key in a section not containing frame 0 (217); CanCreateOpacity / CreateOpacity outside the playback range (285: 2). Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Opacity.cpp:74-274. |
| EPOS-DEFER-133 | Lifetime of the TCommands classes defined in .cpp | EPOS-BUG-187, EPOS-BUG-189 | 4 | One per class (camera cut track commands, three filters): the command is still found while another instance is alive. No exposure needed: lookup by context and name. Location: Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutTrackEditor.cpp:45-99; Source/EposEditor/EposTracksEditor/Private/Filters/*.cpp. |
| EPOS-DEFER-134 | KeyThumbnail cache | EPOS-BUG-176, EPOS-BUG-304, EPOS-BUG-305 | 4 | Thumbnail width with the hard-coded ratio and time of the last key (176: 2); stale single thumbnail (304); single key not at the section start (305). Location: Source/EposEditor/EposTracksEditor/Private/KeyThumbnail/TrackEditorKeyThumbnail.cpp:106-377. |
| EPOS-DEFER-135 | Filters and settings | EPOS-BUG-190, EPOS-BUG-318 | 3 | Note / camera cut filter SupportsSequence( nullptr ) (190: 2); UpdateValues with MinFStop above MaxFStop (318). |
| EPOS-DEFER-136 | Notes: stateful reader, asset left by an undone action | EPOS-BUG-130, EPOS-BUG-281 | 3 | Estimate: the viewport no longer lists a deleted note (130); state of the asset of an undone note (281); of an undone inserted shot (no id of its own). Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Note.cpp:23-139. |
| EPOS-DEFER-137 | ToolsTake | EPOS-BUG-146, EPOS-BUG-236 | 2 | SwitchTake / CreateTake given a section which is not a board section, DuplicateAsset failing (146); SwitchTake on a locked section (236). Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Take.cpp:38-140. |
| EPOS-DEFER-138 | CreateAnimationCut on a layer without cell | EPOS-BUG-144 | 1 | Result of a cut on a layer without cell. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_AnimationCut.cpp:195, :204. |
| EPOS-DEFER-139 | TextCommited with an unbound delegate | EPOS-BUG-298 | 1 | Enter with an unbound delegate stores the name and does not assert. Location: Source/EposEditor/EposTracksEditor/Private/EposTracksToolbarHelpers.cpp:128-137. |
| EPOS-DEFER-140 | FindNextFreeAnimationLocation with a candidate location on the camera | EPOS-BUG-153 | 1 | An animation actor already at the camera location, asked for that same location: the search must end (today the direction is zero and the loop never ends, so the test would hang the run). Reachable through the existing wrapper of the file-static function; production never gives this input while the focus distance is the constant 200. Source: S15 l.751. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Animation.cpp:57-83 (call :140). |
| EPOS-DEFER-141 | Section interface of a board section once destroyed | EPOS-BUG-161 | 2 | What a destroyed FCinematicBoardSection leaves on its UMovieSceneCinematicBoardSection: the widget-height attribute is no longer bound to it (today GetWidgetHeight then reads a dangling this); the OnSequenceChanged delegate is no longer bound to it. Both capture a raw this and the destructor is empty; the fixtures of the Core and Undo test files remove them themselves (UnbindBoardTrackEditorTestSection). The brushes of the timeline thumbnails not deleted by the destructor are a leak without observable: not counted. Source: HDR (BoardTrackEditor, Core and Undo). Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:203-214, :229-236. |
| EPOS-DEFER-142 | ShotSequenceTools::GetTransformKeys given a section which is not a transform section | EPOS-BUG-294 | 1 | No key is generated and nothing is dereferenced (today the result of the Cast is dereferenced unchecked; the 7 existing tests give a transform section). Reached through the existing FTest wrapper. Source: HDR (ToolsCommon). Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:484-485 (callers :870, :892; EposSequenceTools_Camera.cpp:1022). |
| EPOS-DEFER-143 | Frame given to ShotSequenceTools::CreateAnimation | EPOS-BUG-274 | 1 | Start of the timeline section for a given frame, by the tool and by the library CreateAnimation (today the parameter is unused and the section takes the playback range), or the parameter removed. Source: HDR (ShotLibrary Assets, Integration.CameraAndAnimation). Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Animation.cpp:160, :420 (forwarded :450); Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:525. |
| EPOS-DEFER-144 | CreateAnimationCut where nothing is cut, and on an animation whose first cell does not start at the frame 0 | EPOS-BUG-277, EPOS-BUG-319 | 4 | No transaction and no modified section when nothing is cut: frame on the first frame of a cell, frame outside every timeline section, unknown binding (277: 3); frame of the cut key on the frame grid for an animation not starting at 0 (319: today shifted by a few ticks; the defect is in Source/Iliad/OdysseyAnimationTracks/Private/OdysseyAnimationTimelineTrack.cpp:52, and the tests give the tool an animation starting at 0 to avoid it). EPOS-DEFER-138 holds the layer without cell (EPOS-BUG-144) only. Source: HDR (ShotLibrary Core). Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_AnimationCut.cpp:154-212 (transaction :156, Modify :212), :34-90 (CanCreateAnimationCut). |
| EPOS-DEFER-145 | Note functions of BoardSequenceTools on a section playing a nested board | EPOS-BUG-283 | 3 | One per function, CreateNote, DeleteNote, GetAllNotes: today the note is created in, deleted from and listed for the inner board (no 'inner sequence is a shot' check). EPOS-DEFER-125 (EPOS-BUG-148) and EPOS-DEFER-129 do not hold it. Source: HDR (Integration.Notes). Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Note.cpp:23, :88, :141. |
| EPOS-DEFER-146 | CreateTake with a revision control provider enabled | EPOS-BUG-290 | 1 | The take file saved by the asset tools holds the name elements and the inner content of the take, not those of the original shot. The decision is not enough: the test also needs an enabled provider (the tests are skipped with one today, and the documented run uses none). Source: HDR (Integration.CloneAndTakes). Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Take.cpp:38-100 (DuplicateAsset :75). |
| EPOS-DEFER-147 | SMetaKeysArea: second mouse button during a press, mouse capture lost during a drag | EPOS-BUG-166 | 2 | A second mouse button pressed while the left button is held on a key, before any move, is ignored (no abort, the press goes on); a drag whose mouse capture is lost ends without abort (keys left or restored, as decided). Estimate, one test each; the capture loss may not be reproducible off screen (not verified). The bug must be decided AND a light exposure done: the Ids / wrappers of EPOS-DEFER-061 (same widget). Fatal today (checkNoEntry / check). Estimate, one test each; the capture loss may not be reproducible off screen (not verified). The null sequence case of the bug is not reachable by a test: not counted. Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SMetaKeysArea.cpp:211-214 (checkNoEntry in state kPressing of OnMouseButtonDown), :341 (check( HasMouseCapture() ) in OnMouseMove; same check at :237 and :257 in OnMouseButtonUp), :368-369 (GetSequence() dereferenced). |
| EPOS-DEFER-148 | Animation rows of a board section: spawnable animation, binding renamed elsewhere | EPOS-BUG-169, EPOS-BUG-170 | 2 | The animation list of a board section whose shot holds a spawnable animation is rebuilt without dereferencing null (the spawnable animation gets a row, or is left out, as decided) (169: 1). After a binding is renamed outside the board section (movie scene / Sequencer outliner), the title of its animation row shows the new name at the next tick (170: 1). The bug must be decided AND the light exposure of EPOS-DEFER-060 done (FTest accessor to the list, Ids of the rows); EPOS-DEFER-060 counts neither case. Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionAnimations.cpp:3454 (FindBinding result stored), :3459-3472 (dereferenced in the sort), :3476-3479 (dereferenced in the guid loop), :3521 (FindPossessable dereferenced); Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionAnimations.cpp:3483-3498 (need_rebuild compares guids only), :742-746 (HandleTitleText returns the cached mBinding.GetName(), :745). |
| EPOS-DEFER-149 | Timeline keys widget: timeline section added after the widget was built | EPOS-BUG-171 | 1 | A cut changed in a timeline section added to the animation after the keys widget was built refreshes the timeline channel proxy of the board section (today only the sections existing at Construct are listened to). The bug must be decided AND the light exposure of EPOS-DEFER-062 done (wrappers of the cpp-only keys widget). Not verified: that the widget can be built without rendering. Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionAnimations.cpp:1212-1228 (SetDelegates, subscriptions :1223-1228, called once from Construct :1144). |
| EPOS-DEFER-150 | Note row of a board section whose note became invalid | EPOS-BUG-175 | 1 | A note row whose section loses its note (note asset removed or section invalid) no longer shows the first line of the old text. The text of a note row is already read by the Driven tests (no new Id). Not verified: that the row survives the loss of its note (a rebuilt row has an empty cache). Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionNotes.cpp:181-192 (CacheLines, early return :184-185; cached line shown at :88-98). |
| EPOS-DEFER-151 | Undo history of the camera tools: snap of a possessable camera, empty transactions | EPOS-BUG-268, EPOS-BUG-269 | 4 | Undo of 'Snap Storyboard Camera To Viewport' on a possessable camera gives its previous transform back to the camera actor (today only the keys are restored: SetActorTransform without camera_actor->Modify()) (268: 1). No undo entry is recorded by ShotSequenceTools::SnapCameraToViewport on a read-only movie scene; none when there is no transform section at the frame; none by ShotSequenceTools::CreateCamera when there is no current level viewport (today an empty transaction is opened first in the three cases) (269: 3). The existing Undo tests use a spawnable camera and assert the keys only; no test reads the undo history in the three cases of 269. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:548 (SetActorTransform; section Modify at :554); Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:511-516 (SnapCameraToViewport :506, transaction :511); CreateCamera :114, transaction :143, return at :155-156 (SpawnAndBindCamera null without current viewport, :234-235). |
| EPOS-DEFER-152 | FindTimelineTrackAndSections on a timeline track holding a foreign section | EPOS-BUG-276 | 1 | For a timeline track holding a section which is not a UOdysseyAnimationTimelineSection: ShotSequenceHelpers::FindTimelineTrackAndSections returns no null entry (or the tools skip it); today the unchecked Cast result is added and BoardSequenceTools::IsAnimationInEditionMode dereferences it at :968. Hand-built state (the track accepts any section, the Sequencer UI never does it): low value. The 'true' answer of IsAnimationInEditionMode stays under EPOS-DEFER-009. Not verified by a run. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Animation.cpp:968 (BoardSequenceTools::IsAnimationInEditionMode :948), :333-339 (SpawnAndBindAnimation); source of the null entries: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:1015, :1022 (FindTimelineTrackAndSections :989). |
| EPOS-DEFER-153 | Note tools: read-only shot, null sequence, null clone source | EPOS-BUG-280, EPOS-BUG-284 | 4 | ShotSequenceTools::CreateNote in a shot whose movie scene is read-only creates nothing: no note asset, no note track (today the note asset and the note track are both created) (280: 1). ShotSequenceTools::DeleteNote with a null sequence does nothing (today iSequence->GetMovieScene() at :108 before the validity tests); ProjectAssetTools::CloneAnimation with a null animation to clone returns null without engine error; ProjectAssetTools::CloneNote with a null note to clone returns null without engine error (284: 3). 280: in 5.9 the call does not crash (UMovieScene::AddTrack does not test read-only); the contested point is the missing read-only guard of the tool (text of the bug corrected in EposSuspectedBugs.md on 2026-12-23). The CreateNote test and the two clone tests are of the Assets kind. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Note.cpp:61-65 (CreateNote :42; ensure( newTrack ) at :62, dereference at :65; note asset created at :52; no read-only test before); Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Note.cpp:108 (DeleteNote :106); Source/EposEditor/EposTracksEditor/Private/Tools/ResourceAssetTools.cpp:91 (CloneAnimation :75), :108 (unused iterator in CreateNote :102), :167 (CloneNote :157). |
| EPOS-DEFER-154 | ShotSequenceTools::CreateOpacity: nothing to key, finite sections not holding the frame | EPOS-BUG-286, EPOS-BUG-287 | 3 | ShotSequenceTools::CreateOpacity records no undo entry and sends no change notification when every binding is already keyed at the frame; the same when no section is found at the frame (286: 2). For a binding whose material track has finite sections not containing the frame: CanCreateOpacity and CreateOpacity agree (either the key is created, or CanCreateOpacity is false); today CanCreateOpacity is true and CreateOpacity skips the binding (287: 1). The second case of 286 is the state of 287: it disappears if 287 is decided as 'the key is created'. Not reproduced. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Opacity.cpp:144 (transaction, CreateOpacity :142), :175-178 (notification); Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Opacity.cpp:154-156 (CanCreateOpacity :74-79); Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:1157-1167, :1189-1193. |
| EPOS-DEFER-155 | Name text box of MakeCameraEntries / MakeAnimationEntries never destroyed | EPOS-BUG-299 | 2 | The name text box built by MakeCameraEntries with iFocus is destroyed when the menu widget is released without having been shown; the same for MakeAnimationEntries (today the timer lambda holds a strong pointer on the widget which owns it, so the text box is never destroyed). Core test with a weak pointer on the text box, no window. Deduced by reading, not verified by a run. The GetWindow() half of the bug gives no test. Location: Source/EposEditor/EposTracksEditor/Private/EposTracksToolbarHelpers.cpp:175-192 (MakeCameraEntries :142) and :230-247 (MakeAnimationEntries :197); RegisterActiveTimer :178, :233; GetWindow() :185, :240. |
| EPOS-DEFER-156 | FMetaChannel: time returned by Move, clamp range open at its start, expired channel handle, sum overflow | EPOS-BUG-300, EPOS-BUG-301, EPOS-BUG-302, EPOS-BUG-303 | 6 | Time returned by FMetaChannel::Move for a meta key with several sub keys at different offsets (first or last sub key, as decided); time returned for a meta channel created with CreateFromTimeAndBeyond (several meta keys) (300: 2). FMetaChannel::Move with a clamp range open at its start (TRange::AtMost / LessThan): the key is kept before the end of the range and nothing asserts (today GetLowerBoundValue() at :363 asserts on the open bound) (301: 1). A meta channel whose channel handle expired (channel proxy of the section rebuilt): CreateFromTime skips the expired sub key instead of dereferencing it; CreateFromTimeAndBeyond does the same (302: 2). Time of a meta key whose sum of sub key ticks exceeds int32 is the average of the sub keys (today the FFrameNumber sum at :150 overflows) (303: 1). 302: the dereference of the build (:149) gives no test. 303: the precision half of the bug is not contested (for non-negative ticks the result equals the integer average), only the overflow is held; reasoned by reading, not run. Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/MetaChannelProxy.cpp:329, :436-437 (Move :327; disabled branch :512); Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/MetaChannelProxy.cpp:354, :363 (test of the upper bound only at :352); Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/MetaChannelProxy.cpp:282 (FillWithTime), :314 (FillWithTimeAndBeyond :291), :149 (Build); check at :198; guard in Move :388-390; Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/MetaChannelProxy.cpp:145-152 (sum at :150, division at :152). |
| EPOS-DEFER-157 | KeyThumbnail: replaced single thumbnail kept by the pool, thumbnail size 0, empty boundary on a key | EPOS-BUG-306, EPOS-BUG-307, EPOS-BUG-330 | 3 | When the reference frame changes, the replaced single thumbnail is no longer held by the thumbnail pool (a weak pointer on it expires); today it stays queued in the pool with a raw delegate on the cache (306: 1). Tick with a thumbnail size of 0 (or less) in UMovieSceneUserThumbnailSettings makes thumbnails whose time range is not empty (clamped size, as the engine GetClampedThumbnailSize) (307: 1). GenerateData with an empty (inverted) boundary whose lower bound value equals a key (for example boundary [0, -30) and a key at 0) marks that key as removed too (330: 1). 306: bug 'to verify', the engine base class has the same pattern; the use after free itself stays without test; not verified by a run. Location: Source/EposEditor/EposTracksEditor/Private/KeyThumbnail/TrackEditorKeyThumbnail.cpp:188-205 (Thumbnails.Reset() at :190, CreateRaw at :197; pool filled at :174-176); Source/EposEditor/EposTracksEditor/Private/KeyThumbnail/KeyThumbnailSection.cpp:239-251 (Tick; Settings->ThumbnailSize passed unclamped at :249, width guard :247); Source/EposEditor/EposTracksEditor/Private/KeyThumbnail/TrackEditorKeyThumbnail.cpp:361 (GenerateData :342) with :260-261 (Boundary = Intersection) and :327 (GenerateThumbnails skipped for an empty boundary). |
| EPOS-DEFER-158 | FCinematicBoardTrackEditor::OnRelease does not call the inherited OnRelease | EPOS-BUG-308 | 1 | After OnInitialize then OnRelease the board track editor is no longer bound to the events of the Sequencer bound by the inherited OnInitialize (OnPlayEvent, OnBeginScrubbingEvent, OnActivateSequence, OnChannelChangedWithTime: IsBoundToObject false). The test must call OnInitialize itself. The private members of the engine class are not readable: not counted. Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardTrackEditor.cpp:76-89 (OnRelease; no OnInitialize override; engine FSubTrackEditor::OnInitialize SubTrackEditor.cpp:707-716, OnRelease :718-734). |
| EPOS-DEFER-159 | FNoteSection::GetSectionHeight: view density overload, outer which is not a note track | EPOS-BUG-310, EPOS-BUG-311 | 2 | GetSectionHeight( FViewDensityInfo with a uniform height other than 27 ) of a note section whose track has a row height of 27 (the engine default section height) returns the row height, not the density height (310: 1). GetSectionHeight of a note section whose outer is not a note track returns a height and dereferences nothing (today: null dereference, crash) (311: 1). 311: null dereference today. Location: Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteSection.h:45 and NoteSection.cpp:71-75 (only the deprecated GetSectionHeight() is overridden; engine ISequencerSection.cpp:249-260, DefaultSectionHeight = 27 at ISequencerSection.h:92); Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteSection.cpp:74 (GetSectionHeight :72). |
| EPOS-DEFER-160 | Note track editor: null asset, denied track class, text committed in a read-only sequence | EPOS-BUG-313, EPOS-BUG-335, EPOS-BUG-336 | 4 | HandleAssetAdded( nullptr ) returns false and adds nothing (today: null dereference, crash) (313: 1). When the note track class is denied (UMovieScene::IsTrackClassAllowedEvent returns false), the 'Add Note Track' entry adds no track and does not crash (today: ensure then null dereference of NewTrack) (335: 1). A text committed with Enter on the note track of a read-only sequence (1) adds no section to the track and (2) creates no note asset (336: 2). 335: the test must save, rebind and restore the global delegate UMovieScene::IsTrackClassAllowedEvent; if the ensure is kept by the fix, the test must expect its error. 336: Assets kind. Location: Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteTrackEditor.cpp:277 (HandleAssetAdded :275); Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteTrackEditor.cpp:443-446 (HandleAddNoteTrackMenuEntryExecute :425; transaction :439, Modify :440, ensure :444, dereference :446); Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteTrackEditor.cpp:559-584 (OnNoteTextCommited; guarded siblings at :334 and :436). |
| EPOS-DEFER-161 | FSingleCameraCutSection on a section of another class, or with an open start | EPOS-BUG-314, EPOS-BUG-315, EPOS-BUG-340 | 3 | A FSingleCameraCutSection built on a section which is not a UMovieSceneSingleCameraCutSection has no thumbnail key and does not crash (today: null dereference at construction) (314: 1). OnPaintSection of a camera cut whose range has an open start does not assert (today: GetInclusiveStartFrame checks on the open bound) (315: 1). HandleSetCameraMenuEntryExecute on a section interface whose section is not a UMovieSceneSingleCameraCutSection changes nothing and does not crash (340: 1). 340 is writable only after 314 is fixed (such an interface crashes at construction today). 315: the state is hand-made through the public SectionRange member (low value; no test if the state is judged impossible); the painter is a stub, not verified that it builds (same reserve as EPOS-DEFER-270). Location: Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutSection.cpp:62-67 (BuildThumbnailKeys :60, called from the constructor :35-40 through BuildKeys); Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutSection.cpp:229 (OnPaintSection :224; guarded uses at :112 and :254); Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutSection.cpp:301-303 (HandleSetCameraMenuEntryExecute; Cast dereferenced by SetFlags). |
| EPOS-DEFER-162 | ShotSequenceTools::CreateCameraCut on an engine camera cut track | EPOS-BUG-321, EPOS-BUG-322, EPOS-BUG-408 | 2 | CreateCameraCut on a sequence whose camera cut track is an engine UMovieSceneCameraCutTrack holding a section changes nothing and does not crash (today: null dereference of the Cast) (321: 1). CreateCameraCut on a sequence whose camera cut track is of another class and has no section adds no cut and does not crash (today: null dereference of Cast<UMovieSceneSingleCameraCutTrack>) (322: 1). 321 and 408 describe the same case: 1 test for both. The sequence holding the engine track need not be opened in a Sequencer, so the engine ensure of EPOS-BUG-500 is not on the path. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:356-359 (ShotSequenceTools::CreateCameraCut :340, branch :354); Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:381-383 (ShotSequenceTools::CreateCameraCut, else branch of :374); Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:471-475 (track cast :464); Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:354-359 (same pattern :384-386). |
| EPOS-DEFER-163 | StopPilotingCamera with a null camera | EPOS-BUG-323 | 1 | StopPilotingCamera with a null camera keys nothing and does not crash (today: *iCamera dereferenced at :1003). One behavior for the Shot and Board overloads. EPOS-DEFER-127 holds only the undo. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:1003 (ShotSequenceTools::StopPilotingCamera, private overload :991) with :972-979 (BoardSequenceTools::StopPilotingCamera). |
| EPOS-DEFER-164 | GetSubBindings on possessables whose parents point to each other | EPOS-BUG-325 | 1 | GetSubBindings on two possessables whose parents point to each other ends and returns each binding once (today: endless loop and unbounded memory). Endless loop today: not runnable before the fix (same convention as EPOS-DEFER-120). Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Animation.cpp:855-888 (GetSubBindings, loop :868-883; caller DeleteAnimation :905). |
| EPOS-DEFER-165 | GetTransformKeys: rotation unwound in float | EPOS-BUG-327 | 2 | (1) GetTransformKeys with a previous transform stores a rotation key value which is not exact in float (for example 123.456) without float rounding. (2) In the KeyChanged / KeyGroup modes, an unchanged angle which is not exact in float is not seen as changed and is not keyed. Latent: the only caller passes no previous transform. The existing tests use angles exact in float. Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:454-477 (UnwindChannel in float :456-467, UnwindRotator :470-477) and :550-554 (unwind then IsNearlyEqual on the rotation in GetTransformKeys). |
| EPOS-DEFER-166 | Takes sub-menu of a section which has takes but plays no sequence | EPOS-BUG-331 | 1 | The Takes sub-menu of a section which has takes but plays no sequence is built without crash, one entry per take and none starred (today: sectionObject.GetSequence()->GetPathName() null dereference). Same fixture as the existing SectionTakesMenu tests. Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:1394 (AddTakesMenu :1381; take sequence null-checked :1387-1389). |
| EPOS-DEFER-167 | 'Change Camera' entry of a camera cut: null camera, read-only shot, undo of the created binding | EPOS-BUG-338, EPOS-BUG-339 | 3 | (1) 'Change Camera' with a null camera keeps the camera of the cut. (2) 'Change Camera' in a read-only shot keeps the camera of the cut (today in both cases the guid is invalid and the cut camera is cleared under a 'Set Camera Cut' transaction) (338: 2). One undo after 'Change Camera' to a camera not yet bound restores the previous camera of the cut and removes the binding just created (one user action = one undo step) (339: 1). 339: Undo kind. Location: Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutSection.cpp:299-309 (HandleSetCameraMenuEntryExecute :293; engine FSequencer::GetHandleToObject Sequencer.cpp:4694-4714); Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutSection.cpp:299 (GetHandleToObject creates the binding) versus :305 (transaction opened). |
| EPOS-DEFER-168 | Single camera cut track editor: IsCameraPickable( nullptr ), add-track entry in a read-only shot or once the Sequencer is gone | EPOS-BUG-341, EPOS-BUG-342 | 4 | IsCameraPickable( nullptr ) returns false (today: null dereference before IsValid is evaluated) (341: 1). (1) The 'add single camera cut track' entry cannot execute in a read-only shot without camera cut track (today CanExecute is true and Execute does nothing). (2) IsVisible returns false when the Sequencer of the track editor is gone (today: null dereference). (3) Execute does nothing when the Sequencer of the track editor is gone (today: null dereference in GetFocusedMovieScene before the IsValid test of :470) (342: 3). The test owns the track editor and can close its Sequencer first; the wrappers exist. Location: Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutTrackEditor.cpp:486-489 (IsCameraPickable :484; IsValid evaluated last); Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutTrackEditor.cpp:457-462 (CanExecute), :464-475 (Execute, Sequencer tested at :470 after FindOrCreateSingleCameraCutTrack :431-433 used it), :477-482 (IsVisible, GetSequencer() dereferenced at :479). |
| EPOS-DEFER-169 | Width of the right edge grip of a board section | EPOS-BUG-346 | 1 | A drag started a few pixels (4 px, inside the 8 px engine grip) inside the right edge of a board section resizes the section instead of moving it. Low confidence: a manual check in the real editor must first say whether the grip is really narrower; if it is only the content widget being wider than the section range, no defect and no test. Driven kind. Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp (board section, right edge; no grip or hotspot code in the plugin: engine ISequencerSection::GetSectionGripSize / SSequencerSection::CheckForEdgeInteraction); observed in Source/EposEditor/EposTracksEditor/Private/Tests/Driven/EposTracksEditorDriven_BoardSection_Tests.cpp:316-361. |

### EposSequenceEditor (51 entries, 220 tests)

| Entry | Area | Bug ids | Tests unlocked | Behaviors |
|---|---|---|---|---|
| EPOS-DEFER-170 | Storyboard viewport, notes rows, film overlays (not verified against the code for 122 to 128, 132, 133) | EPOS-BUG-119, EPOS-BUG-120, EPOS-BUG-121, EPOS-BUG-122, EPOS-BUG-123, EPOS-BUG-124, EPOS-BUG-125, EPOS-BUG-126, EPOS-BUG-127, EPOS-BUG-128, EPOS-BUG-129, EPOS-BUG-131, EPOS-BUG-132, EPOS-BUG-133, EPOS-BUG-134, EPOS-BUG-469, EPOS-BUG-472, EPOS-BUG-473, EPOS-BUG-478, EPOS-BUG-514 | 23 | Estimate: pan after zoom / rotation / reset and visible area with a zero widget size (119 / 120: 4); camera bounds following the setting (121: 2); note row outliving its note (131: 4); menu-only form (132); unregistered overlay (133: 2); safe frame and letterbox limits (134: 2); rabatment on a portrait viewport (472 = 478); replies of SetPrimaryFilmOverlay / ToggleFilmOverlay (514: 2); closing point of the safe frame outline (469 = 473); viewport state once the editor is closed (129: 3); SetTime on a viewport which has no Sequencer does nothing and does not assert (122: 1, checked against the code; the same defect is filed a second time with its callstack, see 'Suspected bugs holding no deferred test'). Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/*.cpp. |
| EPOS-DEFER-171 | Blueprint libraries | EPOS-BUG-029, EPOS-BUG-063, EPOS-BUG-064, EPOS-BUG-065, EPOS-BUG-066, EPOS-BUG-067, EPOS-BUG-068, EPOS-BUG-069, EPOS-BUG-070, EPOS-BUG-109, EPOS-BUG-210, EPOS-BUG-351, EPOS-BUG-354, EPOS-BUG-359, EPOS-BUG-380 | 16 | Estimate: ExpandAnimation / IsAnimationCollapsed without Sequencer (064: 2); insert with an end frame not after the start (065 / 029: 2); ImportImageSequence when the editor does not open or no file matches (066 / 109: 2); GetSelectedKeys / SelectKeys (067, 068: 2); playback positions without focused sequence (069); board inner camera cut lock (063); SwitchTake return value (359 = 354); RefreshCurrentEposSequence (380); root under a non-Epos root (210); section-taking board functions while a shot is focused (351: 3). 070: not counted. Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp. |
| EPOS-DEFER-172 | Import (not verified against the code for 107, 108) | EPOS-BUG-106, EPOS-BUG-107, EPOS-BUG-108, EPOS-BUG-109, EPOS-BUG-110, EPOS-BUG-111, EPOS-BUG-112, EPOS-BUG-113, EPOS-BUG-444, EPOS-BUG-446, EPOS-BUG-448, EPOS-BUG-449, EPOS-BUG-450 | 16 | Estimate: literal characters of the pattern (106: 3); keyword twice and order of unpadded ids (107, 108: 2); no matching file (109); unreadable image and mixed sizes (111: 2); typed duration negative, zero, decimal (113: 3); which board / shot is even (449: 2); gap between boards (444 = 450); duration 0 in a file name (446 = 448); import at another display rate (112). Location: Source/EposEditor/EposSequenceEditor/Private/Import/*.cpp. |
| EPOS-DEFER-173 | Board / Shot customizations | EPOS-BUG-054, EPOS-BUG-056, EPOS-BUG-057, EPOS-BUG-058, EPOS-BUG-059, EPOS-BUG-060, EPOS-BUG-061, EPOS-BUG-062, EPOS-BUG-071, EPOS-BUG-082, EPOS-BUG-295 | 15 | Estimate: refused actor dropped on a board and on a shot, notification raised once (058: 3); board Detach / Animation Cut buttons with several animations, mirror of the 4 shot tests, and CanExecute without notification (059: 5); info text keywords (060: 2); closed shot Sequencer takes its commands back (061); zoom command names (071); info bar customization on zero or several objects (082: 2); DeactivateAllLighttables command on a root shot (295). Location: Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp; Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp. |
| EPOS-DEFER-174 | Export converter and naming formatter | EPOS-BUG-088, EPOS-BUG-089, EPOS-BUG-090, EPOS-BUG-093, EPOS-BUG-095, EPOS-BUG-103, EPOS-BUG-213, EPOS-BUG-429, EPOS-BUG-430, EPOS-BUG-431, EPOS-BUG-433, EPOS-BUG-434 | 13 | Estimate: mark, first frame and cut outside the shown range (089: 3); two shots on one root frame, cut and mark (088: 2); dead Sequencer (090); destroyed sequence (095); two camera cuts on the panel frame (093: 2); root board playing a shot directly (430 = 434); shot keywords of a root shot (431); marks overwritten on one frame (429 = 433); aspect ratio ties (103). Location: Source/EposEditor/EposSequenceEditor/Private/Export/ExportConverter.cpp:47-176; Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/ExportImageSequenceNamingFormatter.cpp:121-203. |
| EPOS-DEFER-175 | Several Sequencers on Epos sequences, list of created Sequencers | EPOS-BUG-055, EPOS-BUG-076, EPOS-BUG-080 | 7 | Estimate: active Sequencer among two and closed Sequencer leaving the list (055 / 080: 3); IterateOpenToolkits stop and GetOpenToolkits with two editors (2); second Sequencer created and closed without assert, library target (2). 076 (toolkit never initialized): not counted. EPOS-BUG-055 also forbids every test with two Sequencer fixtures. Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorSubsystem.cpp:96-107; Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:53, :123-124. |
| EPOS-DEFER-176 | Export renderer state and PDF library | EPOS-BUG-018, EPOS-BUG-085, EPOS-BUG-086, EPOS-BUG-087, EPOS-BUG-094 | 7 | Sequencer back at its time and status after a render, RenderPlane false without camera (085 / 086: 3); GetPanelDuration with a dead Sequencer, GetPanelShotName with a null sequence, GetPanelTexture2D without camera (094: 3); notes of inactive sections (018). Location: Source/EposEditor/EposSequenceEditor/Private/Export/SceneRenderer.cpp:44-236; Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFBlueprintLibrary.cpp:100-165. |
| EPOS-DEFER-177 | Render helpers (not verified against the code for 115) | EPOS-BUG-115, EPOS-BUG-453, EPOS-BUG-454, EPOS-BUG-455, EPOS-BUG-456, EPOS-BUG-458, EPOS-BUG-459, EPOS-BUG-460, EPOS-BUG-461, EPOS-BUG-462 | 5 | Estimate: cinematic shot section not created (115, same behavior as 461); level sequence kept alive (454 = 459); different rates (456 = 462); no playback range (455 = 460); equal display names (453 = 458). Location: Source/EposEditor/EposSequenceEditor/Private/Render/EposSequenceRenderHelpers.cpp:49-123. |
| EPOS-DEFER-178 | ToolkitHelpers | EPOS-BUG-073, EPOS-BUG-074, EPOS-BUG-500 | 4 | CreateTrack with a material info (073); the two removed tests on the patched camera cut track (500: 2); SetStoryboardViewport making the storyboard viewport current (074). Location: Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:66-516. |
| EPOS-DEFER-179 | Creation dialog: 'Storyboard Exists' / 'Level Exists' errors | EPOS-BUG-495, EPOS-BUG-496, EPOS-BUG-517 | 3 | Storyboard exists; level exists; empty name beside an existing storyboard. Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardCreationDialog/NewStoryboardDialog.cpp:702-731. |
| EPOS-DEFER-180 | Export dialogs | EPOS-BUG-083, EPOS-BUG-084, EPOS-BUG-096 | 2 | The dialog opens on the tab given by DefaultTab (083 / 084); the path shown equals the path written for a name with and without '.pdf' (096). Location: Source/EposEditor/EposSequenceEditor/Private/Export/ExportDialog.cpp:62-92, :455; Source/EposEditor/EposSequenceEditor/Private/Export/PDF/SPDFExportDialog.cpp:232-236. |
| EPOS-DEFER-181 | State right after CloseEposSequence with the real editor | EPOS-BUG-368, EPOS-BUG-373 | 1 | One test (368 and 373 are the same text twice in the bug list). Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:712. |
| EPOS-DEFER-182 | Asset definitions: asset already opened by another editor type | EPOS-BUG-079 | 2 | Estimate, one per asset definition (board, shot): opening an asset whose root is held by an editor which is not the Epos toolkit does not use that editor as an Epos toolkit. Also needs an asset opened in another editor type (a window; OpenEditorForAsset writes the recent assets of the user, see EPOS-DEFER-044). The nominal path is tested (Integration.FixtureProofs.Assets.ShotOpenedThroughItsAssetDefinitionOpensTheEditorOfTheStoryboard). Source: S16 l.396. Location: Source/EposEditor/EposSequenceEditor/Private/Board/AssetDefinition_BoardSequence.cpp:71; Source/EposEditor/EposSequenceEditor/Private/Shot/AssetDefinition_ShotSequence.cpp:71. |
| EPOS-DEFER-183 | Transport range with a Sequencer without focused sequence | EPOS-BUG-135 | 2 | Estimate: a click sets no time and does not crash; Tick does nothing. DrawKeys and OnPaint have the same dereference but need painting (EPOS-DEFER-241, EPOS-DEFER-280). The case 'no Sequencer' is tested (TransportRange.ClickWithoutSequencerIsHandled). Source: S16 l.349. Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardTransportRange.cpp:85, :100, :165, :190-191, :252-253. |
| EPOS-DEFER-184 | ToolkitHelpers: broadcast for a camera, activated sequence | EPOS-BUG-072, EPOS-BUG-075 | 3 | The listeners of OnNewActorTrackAdded are told (or not, as decided) when the actor added is a cine camera (072: today every actor type but the cameras); a sequence activated which is not the focused one, and an activated sequence whose playback range has an open lower bound: the time set, or the refusal (075: 2, check() and assert today). EPOS-DEFER-178 holds 073, 074 and 500. Source: HDR (Toolkit Core). Location: Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:374-443 (return :394, broadcast :443), :578-588. |
| EPOS-DEFER-185 | FEposSequenceEditorToolkit::GoToFocusedSequence with an unusual path | EPOS-BUG-077, EPOS-BUG-405, EPOS-BUG-406, EPOS-BUG-410, EPOS-BUG-411 | 3 | A board track holding a section which is not a board section: the section is skipped and the focus still reaches the child (077: the Cast result is dereferenced unchecked today); a board playing the same child in several sections: one level pushed on the focus stack (405 = 410: one per matching section today); a path of several elements with one which is null, not played or not a board: where the focus ends (406 = 411; the single-element case is asserted as 'focus kept' by Toolkit.GoToFocusedSequenceKeepsTheFocusWhenTheBoardDoesNotPlayTheNextSequence, to keep or not after the decision). Source: HDR (Toolkit Core, Integration.FixtureProofs Assets). Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorToolkit.cpp:268-297. |
| EPOS-DEFER-186 | Viewport tool bar extension removed when an Epos editor closes | EPOS-BUG-078 | 2 | Closing an Epos editor removes only its own extension of the level viewport tool bar: the entry of the engine Level Sequence editor stays (same owner name today); the entry of a second Epos editor stays (also needs two editors, forbidden by EPOS-BUG-055, see EPOS-DEFER-175). Also a documented limit of the fixture FTestSequenceEditorToolkit. Source: HDR (Toolkit Core, FixtureProofs, SettingsModule, Integration.CreateStoryboard). Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorToolkit.cpp:53, :242, :331. |
| EPOS-DEFER-187 | PDF exported to a path holding non-ASCII characters | EPOS-BUG-098 | 1 | The file is written at that path, or Export returns false (today the path is converted to ANSI and Export still returns true). Also needs the exporter to run, so rendering: see EPOS-DEFER-037 and EPOS-DEFER-289, which do not describe this case. Source: HDR (ExportPDF Core, Integration.Export). Location: Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFExporter.cpp:315. |
| EPOS-DEFER-188 | Shot library called where the tool cannot create | EPOS-BUG-360, EPOS-BUG-362 | 3 | CreateAnimation on a shot without camera returns quietly (ensure today); CreateAnimation and CreateCameraWithAnimation with a board focused do nothing (check() today: 2). EPOS-DEFER-171 holds 351 for the board library only. Source: HDR (Integration.CameraAndAnimation, ShotLibrary Core and Assets). Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:509, :525-537; Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Animation.cpp:420-424. |
| EPOS-DEFER-189 | Timecode of the position read back by GetGlobalPosition / GetLocalPosition | EPOS-BUG-364, EPOS-BUG-369 | 2 | One per function: the frame field of the Timecode counts frames (today it is built from the time in ticks at the tick resolution, so it counts ticks). The setters are in EPOS-DEFER-275. Source: HDR (Integration.ScriptingFacade, EposLibraryA). Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:895-896, :970-971 (same code :1052, :1075). |
| EPOS-DEFER-190 | Most relevant aspect ratio with spawnable cameras | EPOS-BUG-428, EPOS-BUG-432 | 1 | The cameras of the shots which are not under the current time are counted (today only a spawned camera resolves, so only the shot under the time counts; the existing tests use possessed cameras). EPOS-DEFER-174 holds the ties (EPOS-BUG-103) only. Source: HDR (Integration.CameraAndAnimation). Location: Source/EposEditor/EposSequenceEditor/Private/Export/ExportGlobalSettings.cpp:19-76 (GetFirstCamera :38); Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutSection.cpp:102-104. |
| EPOS-DEFER-191 | Aspect ratio of the scene view while the viewport widget has a zero size | EPOS-BUG-481 | 1 | CalcSceneView before the first DrawCanvas gives a finite aspect ratio instead of inf / NaN. EPOS-DEFER-170 holds the pan and the visible area with a zero size (EPOS-BUG-119 / 120), not this line. Source: HDR (ViewportWidget Core). Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:494-557 (division :507, given to ControllingActorViewInfo :551). |
| EPOS-DEFER-192 | Board library: RenameBinding while a shot is focused, create functions with an open lower bound | EPOS-BUG-350, EPOS-BUG-352 | 3 | UBoardSequenceEditorBlueprintLibrary::RenameBinding called with a board section while a shot is focused (shot entered under the board): the binding keeps its name and the editor does not assert (today check() in BoardSequenceTools::RenameBinding) (350: 1). One per function (board library CreateCameraWithAnimation, CreateAnimation): a board section whose lower bound is open creates nothing and does not assert (today TRange asserts in GetLowerBoundValue). Estimate; Assets kind, since a lost guard creates an animation asset (352: 2). Fatal check / assert today. 352: Assets kind. Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:354-367 (tool check: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:136); Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:191, :197 (CreateCameraWithAnimation), :214, :218 (CreateAnimation). |
| EPOS-DEFER-193 | Shot library called while a board is focused, or with a binding of another shot | EPOS-BUG-361 | 3 | Estimate. (1) Shot library RenameBinding while a board is focused: nothing renamed, no assert (today check( IsA<UShotSequence> ) at EposSequenceTools.cpp:159). (2) Shot library GetLighttableState while a board is focused gives the neutral value decided (representative of Activate / Deactivate / CreateAnimationCut, which forward the focused sequence whatever its class and where 'nothing changed' is hardly observable on a board). (3) RenameBinding with a binding proxy whose Sequence is another shot than the focused one, the focused shot holding a binding of the same guid (clone or take): the binding of the focused shot keeps its name (today iBinding.Sequence is ignored). The existing shot library tests only cover a focused shot. Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:594-602 (RenameBinding), :541-590 (ActivateLighttable, DeactivateLighttable, GetLighttableState, CreateAnimationCut); tool: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:157-159 (check at :159). |
| EPOS-DEFER-194 | Library functions on a Sequencer without focused sequence or movie scene | EPOS-BUG-366, EPOS-BUG-376, EPOS-BUG-388 | 6 | One per function: SetGlobalPosition and SetLocalPosition on a Sequencer whose focused sequence is gone leave the time unchanged and do not crash (today the null sequence is given to GetPlaybackPosition, after GetFocusedDisplayRate / GetFocusedTickResolution at :851-852 and :927-928 on the same Sequencer) (366: 2). One per function: GetSelectionRangeStart and GetSelectionRangeEnd give 0 on a Sequencer without focused movie scene (today GetLowerBoundValue / GetUpperBoundValue assert on the unbounded range) (376: 2). Estimate, fixture unproven. One per function, on a Sequencer whose focused sequence has no movie scene for the time of the call: IsEposSequenceLocked gives false; SetLockEposSequence locks nothing and does not crash (today GetMovieScene() is dereferenced) (388: 2). All need a Sequencer fixture without focused sequence, which no test file has yet (unproven; same need as EPOS-DEFER-183). 388: the movie scene of the focused sequence is taken away by the test for the time of the call; if that fixture is refused, no test (defensive null check only). Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:854-856 (SetGlobalPosition), :930-931 (SetLocalPosition); comparison point FocusEposSequence :669-675; Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1619-1643 (GetLowerBoundValue :1626, GetUpperBoundValue :1639); Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1743 (IsEposSequenceLocked), :1773-1775 (SetLockEposSequence). |
| EPOS-DEFER-195 | EScaleActor::kFitToCamera given to the two scale switches | EPOS-BUG-367 | 2 | One per switch (SetCameraFocalLengthAndScaleActor, MoveAndScaleActor) called with EScaleActor::kFitToCamera: the actor is scaled as with kRelativeScale (fallback kept), or the call is refused and the scale kept (as decided). The tests need PRAGMA_DISABLE_DEPRECATION_WARNINGS around the value. Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:734-742 (SetCameraFocalLengthAndScaleActor), :724-730 (MoveAndScaleActor); Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:1248-1252 (case at :1250); Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:978-982 (case at :980). |
| EPOS-DEFER-196 | Selection functions of the library: no Sequencer, foreign objects, order of the channels | EPOS-BUG-377, EPOS-BUG-378 | 6 | Estimate. Without Sequencer, each of SelectKeys, DeselectBindings, SelectMarkedFrames raises 'No epos sequence is open in Sequencer' like the other Select functions, or raises nothing, as decided (3; the script error capture of the tests makes both outcomes assertable). SelectKeys with a section of another sequence raises and selects nothing (1; needs the keyed fixture of EPOS-DEFER-275 to be more than the error). DeselectBindings with a binding of another sequence raises (1; 'deselects nothing' alone is not observable, the foreign guid is simply absent) (377: 5). GetChannelsWithSelectedKeys with keys selected on two channels returns the channels in the order decided (today the iteration order of a TSet of raw pointers filled in the iteration order of the key selection). The DeselectMarkedFrames half brings no test: deselecting an absent index is not observable (378: 1). 378: needs the keyed fixture of EPOS-DEFER-275; the order today follows the iteration of the key selection, so the bug may be weaker than written. Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1383-1420 (SelectKeys), :1472-1481 (DeselectBindings), :1508-1551 (SelectMarkedFrames); Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1553-1565 (DeselectMarkedFrames), :1132-1161 (GetChannelsWithSelectedKeys, TSet<FChannelModel*> :1137). |
| EPOS-DEFER-197 | SetPlaybackSpeed without Sequencer: order of the two guards | EPOS-BUG-379 | 2 | Estimate. Without Sequencer: a null speed raises the error decided (speed error today, or 'no sequence open'); a valid speed raises 'No epos sequence is open in Sequencer' or raises nothing, as decided. Minor. Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:979-992 (speed guard :982-986, Sequencer guard :988). |
| EPOS-DEFER-198 | SetLockEposSequence called outside a transaction | EPOS-BUG-387 | 1 | SetLockEposSequence called outside any caller transaction: one undo gives the sequences back their unlocked state (the function opens its own transaction), or the transaction buffer holds no new transaction (as decided). Undo kind. The existing Undo test wraps the call in its own transaction. Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1765-1796 (Modify() at :1777 and :1788, no FScopedTransaction). |
| EPOS-DEFER-199 | SetCustomColorForChannels with another number of colors than identifiers | EPOS-BUG-391 | 1 | SetCustomColorForChannels called with a number of colors different from the number of identifiers raises a script error (or stays silent, as decided). The refused path returns before the settings are written: no ini guard needed (unlike EPOS-DEFER-278). Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1909-1914. |
| EPOS-DEFER-200 | Subsystem copy / paste: objects of another sequence, of a non-Epos sequence, folders without destination, order of the checks | EPOS-BUG-398, EPOS-BUG-399, EPOS-BUG-400 | 9 | PasteTracks with a destination Sequence and a binding of another sequence: refused or accepted, as decided (1); PasteTracks with bindings only of a non-Epos sequence (ULevelSequence): refused or accepted (1); CopySections, CopyTracks and PasteSections given objects of a non-Epos sequence: refused or accepted (3, one per function) (398: 5). PasteTracks with bindings only (no Sequence) and a ParentFolder: accepted, or refused with an error naming the missing destination sequence (1); the same with Folders (1) (399: 2). CopyFolders with a foreign folder while the focused sequence is hidden by the editor policy raises the policy error, not the 'must belong' error (1); the same for CopyBindings with a foreign binding (1) (400: 2). Estimate. If accepted, CopySections / CopyTracks write the clipboard of the user. 400: needs a focused sequence hidden by the path filter, i.e. the test guard asked by EPOS-DEFER-287 (a mechanic change if the injected policy check is chosen instead). Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorSubsystem.cpp:380-426 (CanPasteTracksInto: binding check :382-391, policy :407-413); :266-290 (CanAccessClipboardObject); Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorSubsystem.cpp:414-426 (DestinationMovieScene null from :398-406); Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorSubsystem.cpp:476-487 (CopyFolders), :608-619 (CopyBindings); comment at Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorScriptingAccess.cpp:37-38. |
| EPOS-DEFER-201 | ToolkitHelpers::HandleOnSelectionChangedSections: no focused sequence, open lower bound | EPOS-BUG-407 | 2 | A selection change on a Sequencer without focused sequence does nothing instead of dereferencing null (1); a selected section with an open lower bound and a closed upper bound not holding the time: the time set, or kept, as decided, instead of the assert of GetLowerBoundValue() (1). The first test needs the Sequencer fixture without focused sequence (same need as EPOS-DEFER-183). Location: Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:616, :623 (HandleOnSelectionChangedSections :593-624). |
| EPOS-DEFER-202 | PatchStandardCameraCutTrack: spawnable camera, shot without camera | EPOS-BUG-409 | 2 | A standard camera cut track patched in a shot whose camera is a spawnable: the new single camera cut is bound to that camera (1); patched in a shot without camera: the standard track and its cuts are kept, or a cut without binding is created, as decided (1). Both tests open a shot holding a standard camera cut track and meet the engine ensure of EPOS-BUG-500 (EPOS-DEFER-178), to decide first. Location: Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:502-509 (PatchStandardCameraCutTrack :479-510); Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:297-320 (ShotSequenceHelpers::GetCameraBinding, possessables only :306-317). |
| EPOS-DEFER-203 | ToolkitHelpers::CreateTrack called again on an existing trimmed transform section | EPOS-BUG-502 | 2 | CreateTrack called again for a binding whose transform track already has a trimmed section, with infinite key areas asked: the section keeps its range (today it becomes infinite); same call with auto set track defaults: the channel defaults of the existing section are kept (today overwritten). The existing tests cover a new section, or a trimmed one without infinite key areas. Location: Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:94-97 (reuse :96), :142-152, :186-189. |
| EPOS-DEFER-204 | Default tracks of an actor created by a board tool while the board is focused | EPOS-BUG-534 | 3 | Camera created by a board tool while the board is focused: its default transform track exists in the shot. Animation created the same way: its timeline track is in the shot; no component binding is added to the board. Deduced by reading, not reproduced (whether the focus changes first was not checked): to confirm by a run before asserting. Needs the real toolkit fixture, which exists. Location: Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:372-384 (CreateDefaultTracksForActor, focused sequence :377, return when the binding is not found :383-384, transform track of a camera :394-396); Source/IliadEditor/OdysseyAnimationTracksEditor/Private/OdysseyAnimationTimelineTrackEditor.cpp:58-90 (OnNewActorTrackAdded, focused sequence :77, :82, component binding :89); Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:44-69 (board tools creating in the inner shot), :309 (broadcast). |
| EPOS-DEFER-205 | Customizations: settings menu, binding context menu and time change with a dead Sequencer or without focused sequence | EPOS-BUG-415, EPOS-BUG-417, EPOS-BUG-418 | 8 | MakeSettingsEntries given a null Sequencer still builds the lighttable command and the three settings commands (1); the settings menu of a board customization whose Sequencer is gone is built without crash (1); the same for a shot customization (1) (415: 3). For the board and for the shot customization (one test each): the context menu extension called once the Sequencer is gone adds no entry and does not crash (2); the extension called with a null object binding model (view model which is not an object binding) adds no entry and does not crash (2) (417: 4). OnGlobalTimeChanged of the board customization on a Sequencer without focused sequence does nothing instead of dereferencing null (418: 1). Estimate. Test-side wrappers to add in Tests/Access for MakeSettingsMenu and ExtendObjectBindingContextMenu (class FTest is already declared in both customizations: no production change). 415: count 1 if one test per cause is wanted. 418: needs the Sequencer fixture without focused sequence. Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceToolbarHelpers.cpp:134-135 (MakeSettingsEntries :132); callers Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1256-1262 and Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:928-934; Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1293-1304 (extender :1282-1290); Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:965-976; Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1639 (OnGlobalTimeChanged :1622). |
| EPOS-DEFER-206 | Export PDF: hierarchy not compiled, panel outside the root range, camera aspect ratio 0, null options or struct | EPOS-BUG-435, EPOS-BUG-436, EPOS-BUG-437, EPOS-BUG-438 | 6 | With a Sequencer whose hierarchy is not compiled yet and a panel of a sub-sequence: GetRootBoardName gives the name of the root board (or stays empty, as decided); GetPanelNotes gives the notes of the root board at the panel frame (or none, as decided) (435: 2). Duration of a panel which is not the last one and lies outside (or runs past) the playback range of the root sequence: clipped / 0 like the last panel, or not, as decided (436: 1). GetPanelTexture2D for a panel whose camera has an aspect ratio of 0 gives no texture (or the decided fallback ratio) and sends no zero-width image to the renderer (437: 1). Export returns false with null PDF options; Export returns false with a null export struct (438: 2). 435: not proven that a Sequencer fixture can be left with a hierarchy not compiled. 436: the unit half of the bug (ticks) is asserted today by ExportPDF.PanelDurationRunsUntilTheNextPanel and LastPanelDurationRunsUntilTheEndOfTheRootSequence, to change if displayed frames are decided. 437: without camera the ratio is 1.77777, not 0 (text of the bug corrected in EposSuspectedBugs.md on 2026-12-23); the truncated width stays under EPOS-DEFER-035. Location: Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFBlueprintLibrary.cpp:33-36 (GetRootBoardName :25), :225-227 (GetPanelNotes :212); Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:668-670 (null hierarchy; a panel of the root sequence returns before, :662-666); Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFBlueprintLibrary.cpp:100-124 (GetPanelDuration; last panel clipped :107-117, zero outside the range :113-114, non-last :118-121); Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFBlueprintLibrary.cpp:158-161 (aspect ratio :158, image_size :161), renderer :163-165, PNGCompressImageArray :188; Source/EposEditor/EposSequenceEditor/Private/Export/ExportGlobalSettings.cpp:19-78 (GetMostRelevantCameraAspectRatio: 1.77777 when no camera is found :78, and :22); Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFExporter.cpp:57 (mPDFOptions dereferenced), :63 (check( pdf_widget )), :65 (*mStruct); constructor :46-51; Export :54. |
| EPOS-DEFER-207 | FImportImageSequenceConverter built with an expired Sequencer | EPOS-BUG-447 | 1 | A converter built with an expired Sequencer creates nothing in the board and does not crash. Crash in the check() of the constructor today. Writable on an empty structure, without rendering: independent of EPOS-DEFER-029. Location: Source/EposEditor/EposSequenceEditor/Private/Import/ImportImageSequenceConverter.cpp:40 (check on iSequencer.Pin()->, constructor :34), :48, :63, :95, :118, :144, :169 (mSequencer.Pin().Get()). |
| EPOS-DEFER-208 | Storyboard viewport: transport range of zero width, NaN or infinite zoom and rotation | EPOS-BUG-465, EPOS-BUG-466 | 4 | A click on a transport range of zero width keeps the time of the Sequencer (today it jumps to the end or the start of the view range), or sets the decided time (465: 1). SetZoom with a NaN keeps the zoom (today it sets the maximum zoom 200), or the decided value; SetRotation with a NaN keeps the rotation; SetRotation with +/- infinity returns and keeps the rotation (466: 3). FMath::Clamp of a NaN gives the upper limit, so no NaN time is sent and a NaN zoom becomes the maximum zoom (texts of the two bugs corrected in EposSuspectedBugs.md on 2026-12-23). An infinite rotation never leaves the loops today: not runnable before the fix. Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardTransportRange.cpp:77-90 (SetTime; division by GetLocalSize().X :82, Clamp :83); Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/StoryboardViewportZoomController.cpp:56-70 (SetZoom; Clamp :59, newZoom / oldZoom :60), :24-47 (SetRotation; while loops :30-37, mRotation :44). |
| EPOS-DEFER-209 | Storyboard viewport: arcs of the piloting HUD, key kept after a lost focus, focus of the time box after Enter | EPOS-BUG-464, EPOS-BUG-483, EPOS-BUG-520 | 3 | The piloting HUD paints its four quarter arcs at the decided radii (today radius, 1.4 x radius twice, radius; 1.8 never used) (464: 1). A key held when the application loses the focus (no key-up received) is forgotten by the keyboard listener: GetKey gives no key afterwards. The trigger to call depends on the fix decided (483: 1). After a frame is typed and validated by Enter in the time box of the storyboard viewport, the box no longer holds the keyboard focus (today the text field keeps it and commits again when it loses it) (520: 1). 464: same technique as EPOS-DEFER-280 (paint read from the element list, still to prove under -nullrhi); the arcs are spline elements. 483: the trigger depends on the fix; if the fix is in the widget, the GetInputProcessor wrapper of EPOS-DEFER-074 is needed too. 520: Driven kind; no test if the plain SSpinBox behaviour is accepted. Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewportCameraBounds.cpp:420-421 (two identical DrawArc at radius * offset), offset2 unused :403, DrawArc lambda (MakeCubicBezierSpline) :380-397, HUD block from :376; Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:589-608 (HandleKeyDownEvent :590, key kept :595, HandleKeyUpEvent :601, key cleared :605); read by OnPreviewMouseButtonDown :2835-2838; Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:1038-1055 (time box SNonThrottledSpinBox, Id TimeBox :1039; OnValueCommitted -> OnTimeCommitted :1043, OnValueChanged / OnEndSliderMovement -> SetTime :1044, :1047). |
| EPOS-DEFER-210 | Widget DPI scale kept by the viewport client when the canvas scale is zero | EPOS-BUG-480 | 1 | With a canvas DPI scale of zero, the widget DPI scale kept by the viewport client is the application scale (today 1 whatever the application scale). The bug must be decided AND a mechanic change done: the scale computation extracted from DrawCanvas into a function (DrawCanvas needs an FViewport, an FSceneView and an FCanvas). Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:452-453 (DrawCanvas :450-466; WidgetSize divided by the scale :460). |
| EPOS-DEFER-211 | GetMinTime / GetMaxTime of the storyboard viewport without focused sequence | EPOS-BUG-516 | 2 | GetMinTime with a Sequencer which has no focused sequence gives no value (or the decided value) without crash; same for GetMaxTime. The bug must be decided AND a light exposure done: a wrapper setting the Sequencer of the viewport, plus a test ISequencer (no test class derives from ISequencer today). Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:1985-1997 (GetMinTime, dereference :1991), :1999-2011 (GetMaxTime, dereference :2005); Tick does check :3078-3082; Sequencer set only in OnSequencerChanged :3045-3059. |
| EPOS-DEFER-212 | Film overlays: tint and toggle shared between viewports, grid on a size not divisible, default frames registered again | EPOS-BUG-468, EPOS-BUG-470, EPOS-BUG-471, EPOS-BUG-515 | 5 | Two SFilmOverlay widgets picking the same primary overlay with different tints each paint it with their own tint (today both paint with the tint of the last one which picked) (468: 1). A 3x3 grid on a viewport of 100 x 100 paints its lines at the exact thirds (33.3, 66.7) instead of 33 and 66 (470: 1). A new safe frame instance registered under a default name (after the default one was unregistered) is reached by GetSafeFrameSize / SetSafeFrameSize after RegisterDefaultOverlays; same for a new letterbox instance with Get / SetLetterboxAspectRatio (471: 2). A frame toggled through the options of one SFilmOverlay is enabled (painted) for that widget only: a second SFilmOverlay keeps its own state (today both change, the flag is shared) (515: 1). 515: if the per-viewport state is decided, the two existing toggle tests are to rewrite against it. Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/FilmOverlays.cpp:583-590 (SetPrimaryFilmOverlay, SetTint :588), :592-596 (SetPrimaryTint), OnPaint :603-627 (no tint applied); Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/FilmOverlays.cpp:143-144 (IntervalH / IntervalV as int32, FFilmOverlay_Grid::Paint :141); Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/FilmOverlays.cpp:648-668 (RegisterSafeFrame lambda :650-658, DefaultSafeFrames.Add :655, letterbox :663-668, DefaultLetterBox :666); readers FindRegisteredSafeFrame :525-529 and FindRegisteredLetterBox :532-536; Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/FilmOverlays.cpp:949-958 (ToggleFilmOverlay, shared registry read :951, flag flipped :955). |
| EPOS-DEFER-213 | Style: image brush whose file is missing | EPOS-BUG-485 | 1 | The image file of every image brush registered by the style of the Epos sequence editor exists on disk (today false for 'EposSequenceEditor.Tabs.Sequencer'). Whatever the decision (line deleted or file added), the statement becomes true; brushes listed through ISlateStyle::GetResources. Not proven by a run. Location: Source/EposEditor/EposSequenceEditor/Private/Styles/EposSequenceEditorStyle.cpp:72. |
| EPOS-DEFER-214 | Several assets of different roots opened in one OpenAssets call | EPOS-BUG-489 | 2 | One per asset definition (board, shot): two assets of different roots opened in one OpenAssets call give the result decided (one editor only, or two editors opened and closed without assert). Depends on the decision of EPOS-BUG-055 (EPOS-DEFER-175), which forbids two Sequencers in a test today. Location: Source/EposEditor/EposSequenceEditor/Private/Board/AssetDefinition_BoardSequence.cpp:64-82 (new toolkit :79-80); Source/EposEditor/EposSequenceEditor/Private/Shot/AssetDefinition_ShotSequence.cpp:64-82 (new toolkit :79-80). |
| EPOS-DEFER-215 | OnCreateStoryboard, import type, when no Epos editor is opened on the created board | EPOS-BUG-497 | 1 | In the import type, when no Epos editor is opened on the created board (opening failed, or another editor type holds it), the handler does not run the image sequence converter and does not crash: the created board stays without imported content, or the result decided. The bug must be decided AND the mechanic change of EPOS-DEFER-032 done (opening of the editor behind a replaceable step): one more test on that change, not counted in EPOS-DEFER-032. Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardCreationDialog/NewStoryboardDialog.cpp:825-828 (CreateBoard :815, OpenEditorForAsset :821, static_cast :826, check :828, converter :830). |
| EPOS-DEFER-216 | Toolkit still held after a first map change | EPOS-BUG-504 | 1 | A toolkit still held after a first map change does nothing on a second map change: the closed event is broadcast once. Four tests already send one map change through the wrapper. If the fix only removes the delegate binding in OnClose, the test has to go through FLevelEditorModule::BroadcastMapChanged, which reaches every listener of the editor. Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorToolkit.cpp:396-403 (binding :236, unbinding in the destructor :146, Sequencer closed :149, OnClose :328, removal from sgOpenToolkits :333). |
| EPOS-DEFER-217 | Export image sequence: file name of a panel of a shot without camera cut | EPOS-BUG-509 | 2 | The file name of a panel coming from a mark of a shot without camera cut has its shot keywords replaced (today left as literal '{shot-index}'); same for a panel coming from the first frame of a shot whose camera cut does not cover that frame. Neighbouring cases are in EPOS-DEFER-174. The private lookups are reachable through the existing FTest. Location: Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/ExportImageSequenceNamingFormatter.cpp:120-177 (GetShot :121, visitor VisitSection :126-147, camera cut test :133-135, time test :137-139). |
| EPOS-DEFER-218 | Import tiles: gap between two boards whose shots have the same id, duration of 1000 frames or more | EPOS-BUG-510, EPOS-BUG-511 | 3 | The tile of the last panel of the last shot of a board is followed by a gap when the first shot of the next board has the same shot id (b1-s01 then b2-s01; no gap today) (510: 1). The text shown for a duration of 1000 frames or more is accepted unchanged by the verification of the tile (today refused because of the group separator); committing that shown text keeps the duration (today '1,000' is read as 1) (511: 2). Same file as EPOS-DEFER-172, other behaviors. 511: the shown text depends on the culture of the editor: the test has to fix it. Location: Source/EposEditor/EposSequenceEditor/Private/Import/SImportPanelTileView.cpp:295-313 (comparison of the ids :308); Source/EposEditor/EposSequenceEditor/Private/Import/SImportPanelTileView.cpp:226-245 (AsNumber :229, Atoi :235, IsNumeric :241). |
| EPOS-DEFER-219 | Camera cut lock set through the library: view given back to the viewport | EPOS-BUG-529 | 3 | Viewport moved between the opening of the Sequencer and the lock set through the library: the lock removed gives back the view the viewport had when the lock was set (today the view cached at the first evaluation); with bRestoreOriginalViewportOnCameraCutUnlock off the view is not restored (today always restored); after the lock is removed, closing the Sequencer does not apply the cached view again. Fixture of the Integration.EvaluationAndCameraPiloting tests. Deduced by reading, not reproduced. Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1961-1980 (SetLockCameraCutToViewport, ToggleCameraCutLock commented :1969-1976), :1993-2012 (SetLockBoardInnerCameraCutToViewport, commented :2001-2008); release path Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutEditorHandler.cpp:425-458 (cached view applied :444-450). |
| EPOS-DEFER-220 | Render: shot list of the job, shot display name of the sections | EPOS-BUG-532, EPOS-BUG-533 | 3 | The job of a storyboard of N shots lists N shots (today 1, the section of the root board); each shot of the list names the camera of its camera cut (today none) (532: 2). The cinematic shot section created for a board or a shot made by the tools has the naming convention name of the sequence as shot display name (today the asset name 'BS_<guid>' / 'SS_<guid>') (533: 1). 532: the test builds its own UMoviePipelineQueue job on the transient level sequence and updates its shot list without rendering (the job of RenderMovie stays behind EPOS-DEFER-040). Deduced by reading, not run: the wanted result is to decide. Location: Source/EposEditor/EposSequenceEditor/Private/Render/EposSequenceRenderHelpers.cpp:47-140 (CreateLevelSequenceTransient, shot track :100-101, sections :103-138); job of the product: Render/EposSequencePipelineRenderer.cpp:77-131 (ShotInfo read :123); Source/Epos/EposTracks/Public/SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.h:19-20; MovieSceneCinematicBoardTrack.h:23-24; Source/EposEditor/EposSequenceEditor/Private/Render/EposSequenceRenderHelpers.cpp:110-118 (CreateNewSection :110, SetSequence :118, no SetShotDisplayName); sort by display name :54-58. |

Bugs which also sit on a mechanic or light entry (the change of the entry is needed too): EPOS-DEFER-001 (EPOS-BUG-021), EPOS-DEFER-002 (EPOS-BUG-012), EPOS-DEFER-003 (EPOS-BUG-035), EPOS-DEFER-005 (EPOS-BUG-043, EPOS-BUG-044), EPOS-DEFER-006 (EPOS-BUG-049), EPOS-DEFER-007 (EPOS-BUG-292), EPOS-DEFER-010 (EPOS-BUG-173), EPOS-DEFER-011 (EPOS-BUG-151), EPOS-DEFER-012 (EPOS-BUG-159, EPOS-BUG-160, EPOS-BUG-193, EPOS-BUG-328), EPOS-DEFER-014 (EPOS-BUG-191), EPOS-DEFER-016 (EPOS-BUG-163), EPOS-DEFER-020 (EPOS-BUG-329), EPOS-DEFER-021 (EPOS-BUG-279), EPOS-DEFER-022 (EPOS-BUG-152), EPOS-DEFER-023 (EPOS-BUG-177), EPOS-DEFER-027 (EPOS-BUG-105), EPOS-DEFER-029 (EPOS-BUG-110, EPOS-BUG-111, EPOS-BUG-112, EPOS-BUG-531), EPOS-DEFER-031 (EPOS-BUG-096, EPOS-BUG-104), EPOS-DEFER-032 (EPOS-BUG-118, EPOS-BUG-518), EPOS-DEFER-034 (EPOS-BUG-498, EPOS-BUG-499), EPOS-DEFER-036 (EPOS-BUG-114, EPOS-BUG-117), EPOS-DEFER-037 (EPOS-BUG-096, EPOS-BUG-097, EPOS-BUG-099), EPOS-DEFER-040 (EPOS-BUG-116), EPOS-DEFER-043 (EPOS-BUG-102), EPOS-DEFER-045 (EPOS-BUG-348), EPOS-DEFER-046 (EPOS-BUG-091, EPOS-BUG-092), EPOS-DEFER-047 (EPOS-BUG-084), EPOS-DEFER-052 (EPOS-BUG-320), EPOS-DEFER-054 (EPOS-BUG-255), EPOS-DEFER-057 (EPOS-BUG-035), EPOS-DEFER-063 (EPOS-BUG-167), EPOS-DEFER-067 (EPOS-BUG-333), EPOS-DEFER-072 (EPOS-BUG-083), EPOS-DEFER-073 (EPOS-BUG-100, EPOS-BUG-101), EPOS-DEFER-074 (EPOS-BUG-125, EPOS-BUG-126), EPOS-DEFER-076 (EPOS-BUG-127), EPOS-DEFER-079 (EPOS-BUG-512).

## Checks that cannot be automated

To do by hand, in an editor which renders. The manual checks attached to a mechanic entry are given in that entry.

### EposActors

| Entry | What to check by hand | Why it cannot be automated |
|---|---|---|
| EPOS-DEFER-221 | Open a project saved before the /Epos to /Odyssey rename: boards, shots, plane actors and their meshes load without missing-asset error. | Needs binary pre-rename assets committed in the repository (user decision; then 2 Assets tests). EPOS-BUG-007 is on this path. |

### EposTracks

| Entry | What to check by hand | Why it cannot be automated |
|---|---|---|
| EPOS-DEFER-222 | Play a storyboard in PIE or a cooked client: the player view changes to the camera of each shot at the cuts and is given back at the end. | Needs a game world with a player controller; see EPOS-DEFER-004. |
| EPOS-DEFER-223 | Play a board whose consecutive shots have very different cameras with motion blur and temporal anti-aliasing: no smear at the cuts. With pre-roll on a camera cut section, the textures of the next shot are streamed in before the cut. | Streaming view location, camera-cut flag and motion vector reset have no state a test reads; nothing renders with -nullrhi. |

### EposTracksEditor

| Entry | What to check by hand | Why it cannot be automated |
|---|---|---|
| EPOS-DEFER-224 | Open a storyboard (editor or -RenderOffScreen): each board section shows the thumbnails of its camera keys and the timeline thumbnails of its animations at the right frames; they are redrawn after a key is moved, after a drawing is changed and after 'Refresh' / 'Refresh All'; the camera cut section of a shot shows its thumbnail. | Thumbnail content needs rendering; the tests run with -nullrhi and the pass decided no visual test. The logic around it (which keys, at which time) is tested. |
| EPOS-DEFER-225 | Look at a board track: a section playing a board, one playing a shot and one with its own background color have three different tints; note sections show their text with the note color and font; a camera cut without camera is framed in red; key boxes, key marks, film border, dashed end mark while zooming and scrolling. | OnPaintSection / OnPaint results are pixels. The tint value alone may be asserted with a stub painter, see EPOS-DEFER-270. |
| EPOS-DEFER-226 | Insert a shot and clone a section: the new section flashes. | ThrobSectionSelection is a visual effect. |
| EPOS-DEFER-227 | Open the create-camera and create-animation popups: the caret is in the name box, typing then Enter creates with that name (not verified against the code: one Driven trial may work). | The keyboard focus needs an active window and real Slate focus. |
| EPOS-DEFER-228 | Right click a board section, choose 'Rename Board', type a name, press Enter: the section title and the asset display name change. | The in-place edition ends when the menu closes off screen (tried). The rename by double click and the commit handler are tested. |
| EPOS-DEFER-229 | Double click a note section, type 'A', Shift+Enter, 'B', Enter: the note text is on two lines. Same in the new note box of a note track. | The engine reads the platform keyboard state, empty off screen, so the driven key commits like Enter. |
| EPOS-DEFER-230 | Click the Add button of a note track, type a text, press Escape: the menu closes and no note section is added. | Off screen the menu window stays open after Escape and the box never commits: the test would pass for nothing. |
| EPOS-DEFER-231 | Reset the Sequencer outliner to its default width (250 px), hover the board track row: the Add button and the lock check box are visible and clickable. Drag the splitter and hide / show outliner columns: both stay usable. | The tests use a width of 600; the splitter and the column menu save the ini of the user. |
| EPOS-DEFER-232 | In a shot without camera binding, click the Add button of the camera cut track and pick a level camera: a binding and a cut are created and the viewport is piloted. Then 'Change Camera' to another unbound camera. | Creating the binding pilots the real level viewport of the user in a rendering editor. |
| EPOS-DEFER-233 | Trigger each refused action (camera where one exists, animation or take while not allowed, clone in error, board dropped on the track of a shot): check the notification shown. | Notification toasts (text, hyperlink, fading) have no state a test reads. |
| EPOS-DEFER-234 | Drag a shot asset then a board asset from the content browser on the board track: a section is added at the drop place. | The real drag needs the asset thumbnail and the drag decorator window. The function path is in EPOS-DEFER-268. |
| EPOS-DEFER-235 | Change the background color of a section with the color picker; open the hover sub-menus of the section menu. | Engine color picker and hover sub-menus are not drivable off screen. |

### EposSequenceEditor

| Entry | What to check by hand | Why it cannot be automated |
|---|---|---|
| EPOS-DEFER-236 | From Python or a Blueprint, call a Select... function with a foreign object and a subsystem function without opened Epos sequence: a script error is raised in the script, not only a log line. | The RaiseScriptError branch needs a script frame on the stack; a Python-driven test would add a plugin dependency and was never tried. |
| EPOS-DEFER-237 | Export a storyboard of several shots as an image sequence in two view modes: one thumbnail per panel in the dialog, the scale slider resizes them, the folder picker fills the path field, one file per panel named after the pattern, each image shows its panel with the right framing. | Rendered content, native folder pickers. |
| EPOS-DEFER-238 | Export a storyboard as PDF in A4 portrait then landscape: the preview follows the format; the file is created with the '.pdf' extension; the page numbers and the panels follow each other in order, with picture, shot name, duration and notes. | The PDF is drawn from UMG widgets in a render target; the page events are BlueprintImplementableEvent, a native test cannot spy them. |
| EPOS-DEFER-239 | Import a folder of images named after the pattern: one tile per image with its thumbnail and brushes; after creation each shot shows its images in order, each for its duration. | Image content and look of the tiles. |
| EPOS-DEFER-240 | Click Render in the Sequencer of a storyboard: the options window lists the configs and the codecs read from the executable; pick a config in the asset picker; after OK the render queue tab opens with one job; render with an MP4 and a MOV preset and play the video (each shot filmed by its own camera, burn-in notes of the shot being rendered). | Modal window, engine asset picker, real encoding, running movie pipeline (EPOS-BUG-021, 055). |
| EPOS-DEFER-241 | In the storyboard viewport: turn on each film overlay and the camera bounds, pilot a camera, zoom, pan and rotate: shades, HUD arcs and texts, playback track glyphs and play marker are drawn at the right places. | Visual result; needs an FViewport and a scene. |
| EPOS-DEFER-242 | Pan, zoom and rotate with the key held and the mouse; reset; pick the actor to move with the eye dropper (Escape cancels) and with the list; pick a preset in the rotation and zoom menus. | The input pre-processor reads the platform key state; picking is a click in the 3D scene. |
| EPOS-DEFER-243 | Open a storyboard with two shots having different cameras: the storyboard viewport shows the view of the camera of the shot under the time, changes at the cut, is released when the lock is off; the notes of the current shot are listed in the viewport and as overlay (not verified against the code: the limit with the tested logic was not rechecked). | Needs a real level viewport widget and rendering. |
| EPOS-DEFER-244 | Pick a color for the film overlay tint, each frame color and the camera bounds: the viewport and the color block take it, and it is kept after a restart. | SColorBlock has no getter; the picker keeps its own state in the ini of the user. A commit by a typed hex value was never tried. |
| EPOS-DEFER-245 | Cinematics menu: each entry opens its modal dialog with the right size (800x900 / 1600x900); Escape and the close button close it; create a storyboard in the current level, a new level and a new sublevel. Both windows have the title 'New Storyboard Settings': to confirm for the import dialog. | EditorAddModalWindow blocks the test thread; NewLevel replaces the editor map. |
| EPOS-DEFER-246 | Right click a binding, 'Import...' / 'Export...': the file dialog opens, the FBX options show, the exported file holds the selected binding and its children, the hyperlink of the notification opens the folder. | Native file dialogs, engine options UI, file explorer. |
| EPOS-DEFER-247 | Code review of the folder walk of ContainsFolder when it is edited: the VisitedFolders test must stay before the push of the child folders. | The only regression is a hang of the whole run, which the framework cannot interrupt (note under EPOS-BUG-501). |
| EPOS-DEFER-248 | Create a storyboard with clones and takes, save, restart the editor, reopen: same sections, takes and names. Drag the end and the start of a shot section with the mouse: the parents follow, undo restores. | A reload through an asset registry scan needs a restart; the real mouse drag goes through the engine resize tool. |
| EPOS-DEFER-249 | Open a board: check the tool bar and the info bar (DEBUG label in a DebugGame build), the hover sub-menus of the tool bars, an in-place rename started from a menu. | Look, hover sub-menus and in-place editions ended by a closing menu are limits of the driven tests. |
| EPOS-DEFER-250 | Pick 'Odyssey Viewport' in the viewport type menu, then switch back to Perspective: the standard viewport returns with its previous show flags. | Visual result; each switch leaves a per-instance settings residue (EPOS-BUG-347). |
| EPOS-DEFER-251 | Call RestorePreAnimatedState from a script while a shot animates an actor: the actor goes back to its saved state. | Pure relay of the Sequencer; the effect needs an animated property or a render. |

## Other deferred points

No production change is identified for these, or the change is only a fallback. They need a fixture, a proof run, a user decision or a cleanup of the test code.

### EposSequence (2 entries, 10 tests)

#### EPOS-DEFER-252 - Spawned lookups: cases left by fixture limits

- Location: Source/Epos/EposSequence/Private/EposSequenceHelpers.cpp:170-222, :297-556, :1184.
- What is missing: GetCameraBinding / GetAnimationBindings of an unspawned spawnable (writable now, 2); camera and animation found in a shot of a nested board (2); OrTemplate of an unresolved possessable (1); creation of the material track with a component binding (1).
- What is needed: No production change: richer fixtures.
- Tests: 6.
- Source: S15 l.410-429; HDR.

#### EPOS-DEFER-253 - UShotSequence::PostLoad tests writable today

- Location: Source/Epos/EposSequence/Private/Shot/ShotSequence.cpp:74-180.
- What is missing: Deprecated references merged with same guid, locator and flags; containers emptied with one entry; legacy map without and with external path.
- What is needed: No production change: on the model of the board PostLoad tests.
- Tests: 4.
- Source: AUD.

### EposTracks (1 entries, 2 tests)

#### EPOS-DEFER-254 - Camera cut of a child shot versus the cut of its parent board

- Location: Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutTrackInstance.cpp:664-685.
- What is missing: The child cut wins while the shot plays; the parent cut comes back when the shot ends. Not checked: whether a board can hold a camera cut track in the product.
- What is needed: No production change: fixture of the EvaluationAndCameraPiloting integration tests.
- Tests: 2.
- Source: AUD.

### EposNamingConvention (2 entries, 4 tests)

#### EPOS-DEFER-255 - Naming tests to host in another module

- Location: Source/EposEditor/EposNamingConvention/Private/NamingConvention.cpp:349, :451 (:469).
- What is missing: The animation actor takes the folder of the camera; cameras and animation actors of a spawnable binding counted. GenerateNoteAssetPathName of the Blueprint library is no longer counted: see 'Items dropped at verification'.
- What is needed: No production change: host them in a module which can delete actor folders and open a Sequencer.
- Tests: 3.
- Source: HDR.

#### EPOS-DEFER-256 - Property customizations of the pattern structs

- Location: Source/EposEditor/EposNamingConvention/Private/EposNamingConventionModule.cpp:49-74, :83-85.
- What is missing: The four pattern structs have a registered customization (test deleted from the integration file, never re-created). EPOS-BUG-047: the animation customization is never unregistered.
- What is needed: No production change.
- Tests: 1.
- Suspected bugs on the path: EPOS-BUG-047.
- Source: P2 l.153.

### EposTracksEditor (18 entries, 97 tests)

#### EPOS-DEFER-257 - Paths not proven headless or needing a richer fixture

- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Board.cpp:910, :963, :1108, :1130, :1163; EposSequenceTools_Camera.cpp:131, :340, :778, :899; EposSequenceTools_Animation.cpp:420-436, :893, :1020; EposSequenceTools_AnimationCut.cpp:97-169; ResourceAssetTools.cpp:37, :75; Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteTrackEditor.cpp:189, :275, :376.
- What is missing: Clone of a possessed camera or animation actor (DuplicateActors, ReplaceBindingWithActors); CreateCameraCut paths; CreateAnimation and CreateCamera in a locked level (the fixture exists: share it); DeleteAnimation of a spawnable and under a board; visibility kept after a respawn; cut on several animation bindings and guards of the board cut; opacity key on a spawned animation under a board; animation asset with a background color, format, layer class; note attached to a binding; MetaChannel Move with sub-frame times; KeyThumbnail Tick.
- What is needed: No production change identified: one exploratory run or a new fixture each (second animation actor in FTestAnimationCutShot, shared locked level fixture).
- Tests: 23.
- Source: S15 l.185-190, 203-204, 219-220, 240, 245, 366, 375, 690, 736, 902-906, 939, 946, 995, 1013-1014.

#### EPOS-DEFER-258 - Undo tests of the Sequencer-based tools

- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Board.cpp:686, :836; EposSequenceTools_Take.cpp:38; EposSequenceTools_Camera.cpp:91, :114; EposSequenceTools_Animation.cpp:420, :712, :893, :1075; EposSequenceTools_Opacity.cpp:142; Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutTrackEditor.cpp:368.
- What is missing: Undo of InsertBoard, CreateCameraWithAnimation, CreateCamera, create / detach / delete / toggle visibility of an animation, the material track of CreateOpacity, a dropped camera, and the answer of an opened Sequencer to an undo: the expected state is not derivable by reading. Undo of CloneSection and CreateTake is in EPOS-DEFER-121.
- What is needed: No production change: one exploratory run per tool, then tests in the existing Undo files. EPOS-BUG-264 / 265 / 275 are on the creation paths.
- Tests: 10.
- Suspected bugs on the path: EPOS-BUG-264, EPOS-BUG-265, EPOS-BUG-275.
- Source: S15 l.147, 173, 191, 227, 243-244, 260-261, 282, 386, 739, 901, 924; P2 l.49-52, 144-147.

#### EPOS-DEFER-259 - ToolsCamera / ToolsTake paths needing an exploratory run

- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:114, :232, :321, :778, :899, :972, :983; EposSequenceTools_Take.cpp:94-103, :139-141, :186-187.
- What is missing: CreateCamera: binding name, folder, focus settings, broadcast count; PilotCamera / EjectCamera with VMI_Unknown; camera piloted again after CreateTake and SwitchTake (to host in EposSequenceEditor, whose test Sequencer uses the Epos spawn register).
- What is needed: No production change. EPOS-BUG-289 and 344 touch the take part.
- Tests: 10.
- Suspected bugs on the path: EPOS-BUG-289, EPOS-BUG-344.
- Source: S15 l.169-172, 253, 255, 939, 973.

#### EPOS-DEFER-260 - Behaviors needing the real toolkit: selection after a tool

- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Board.cpp:714-715, :755-756, :895-896; EposSequenceTools_Take.cpp:117; EposSequenceTools_Note.cpp:70; EposSequenceTools_Animation.cpp:1146, :1212.
- What is missing: Section selected after InsertShot, CloneSection, CreateTake, CreateNote, SelectSingleAnimation; outliner and Sequencer selection synchronization. A section created by the tool itself was found not selected in a driven attempt (see EPOS-BUG-345); a section existing before the call is likely testable now.
- What is needed: No production change: Integration tests in EposSequenceEditor after one proof run.
- Tests: 7.
- Suspected bugs on the path: EPOS-BUG-345.
- Source: S15 l.9, 150, 194, 218, 256, 387, 442, 651, 737, 862.

#### EPOS-DEFER-261 - Tests left to write with an existing fixture

- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:625; Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutTrackEditor.cpp:484; SingleCameraCutSection.cpp:187; Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteTrackEditor.cpp:559; Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:98-106, :1432.
- What is missing: The added key takes the key interpolation of the Sequencer; a camera hidden from the outliner is not pickable (flag set by reflection); GetCameraForFrame gives the template of an unspawned spawnable; undo of the note typed with Enter; FViewCachedState holds the view range of a real Sequencer (after EPOS-BUG-332); driven resize by the left edge.
- What is needed: No production change.
- Tests: 6.
- Suspected bugs on the path: EPOS-BUG-281, EPOS-BUG-332.
- Source: S15 l.773, 840, 860, 880-881, 1041-1042.

#### EPOS-DEFER-262 - Behaviors waiting for a user decision (no bug id, except EPOS-BUG-261 for the shot steps)

- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Board.cpp:127-149 (StepToNextShot), :154-176 (StepToPreviousShot), :182-266 (FindNextOrPreviousShot); EposSequenceTools_Animation.cpp:1183 (SelectMultiAnimation); Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardTrackEditor.cpp:346 (CanHandleAssetAdded).
- What is missing: Two sections starting at the same time and a section without start frame (2; the first is also the third case of EPOS-BUG-261); a step to the next / previous shot when the neighbour section plays a board (the step enters the board) and when it plays no sequence (the focus goes on a section without sequence) (EPOS-BUG-261: 2); SelectMultiAnimation drops the other selected actors (1); end state of a shot asset dropped on a board which has a board track (1).
- What is needed: User decision on the wanted behavior.
- Tests: 6.
- Suspected bugs on the path: EPOS-BUG-261.
- Source: S15 l.688-689, 737; S16 l.1147; HDR.

#### EPOS-DEFER-263 - Test Sequencer on a ULevelSequence, another sequence class refused

- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Board.cpp:686, :722; Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardTrackEditor.cpp:454; Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteTrackEditor.cpp:117; Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutTrackEditor.cpp:276.
- What is missing: Writable now (2): the note and camera cut track editors refuse a sequence which is neither Epos nor a level sequence (share CreateFiltersSettingsTestOtherSequence). After a proof run (3): InsertShot / InsertBoard on a level sequence return null; board track editor SupportsSequence with a level sequence focused.
- What is needed: No production change.
- Tests: 5.
- Source: S15 l.146, 346, 367, 385, 402-403.

#### EPOS-DEFER-264 - Undo / redo of a camera cut added by drop, camera picker or binding picker

- Location: Source/EposEditor/EposTracksEditor/Private/SingleCameraCutTrack/SingleCameraCutTrackEditor.cpp:397, :413, :583-610.
- What is missing: Undo of the cut added by the three paths; redo of the two existing undo tests. Assert the section count, not its range (EPOS-BUG-246 / 316).
- What is needed: No production change: move the fixtures of the Core file to the shared test utils.
- Tests: 5.
- Suspected bugs on the path: EPOS-BUG-246, EPOS-BUG-316.
- Source: S15 l.882-883, 893.

#### EPOS-DEFER-265 - Timeline meta channel and channel proxies of a board section

- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:675-689, :692, :734, :965-1012.
- What is missing: GetAnimationTimelineChannelProxy holds the proxy of the timeline section; GetAnimationTimelineMetaChannel has one key per cut for cuts far apart, with the right frames and sub keys; GetAnimationOpacityChannelProxy exposes the opacity key of a spawned animation under a board.
- What is needed: None blocking: the null texture guards exist and a fixture with a cell under a board is proven (FTestAnimationCutBoard). Tests not written. EPOS-BUG-343, the render thread side of the crash of EPOS-BUG-159 / 328, kept this fixture out until commit 2c604d41d: it is given as fixed, so nothing is waiting for a decision here.
- Tests: 4.
- Suspected bugs on the path: EPOS-BUG-159, EPOS-BUG-328, EPOS-BUG-343.
- Source: S15 l.965-967, 1007; AUD; HDR.

#### EPOS-DEFER-266 - Menu entries which create assets, by click

- Location: Source/EposEditor/EposTracksEditor/Private/EposTracksEditorCommands.cpp:22-23; Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:1280-1288; Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionNotes.cpp:313-336.
- What is missing: 'New Shot', 'New Board', 'New Take', 'Create a new Note' clicked: on standby by policy.
- What is needed: No production change: a driven fixture opened on the sandbox storyboard.
- Tests: 4.
- Source: S15 l.1046, 1072, 1076.

#### EPOS-DEFER-267 - PassesFilter of the three filters, GetState without layer

- Location: Source/EposEditor/EposTracksEditor/Private/Filters/*.cpp; Source/EposEditor/EposTracksEditor/Private/Tools/LighttableTools.cpp:188.
- What is missing: Which tracks each Epos filter keeps (needs the outliner view-model items); GetState on an animation without any layer.
- What is needed: No production change: one proof run.
- Tests: 4.
- Source: S15 l.194, 295, 349, 401.

#### EPOS-DEFER-268 - Asset dropped on the board track, by function

- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardTrackEditor.cpp:721-751 (refusal with a notification :733-739, FSubTrackEditor::OnDrop :745, UpdateViewRange :748).
- What is missing: A valid shot dropped adds its section; an unsupported asset is refused; an accepted drop grows the view range.
- What is needed: No production change to try first: share FNoteTrackEditorTestAssetDragDropOp and make one proof run. Only if the notification is unsafe without window: split OnDrop.
- Tests: 3.
- Source: S15 l.348, 1005.

#### EPOS-DEFER-269 - BoardSequenceTools::UpdateViewRange lost its tests

- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:71.
- What is missing: An inverted range keeps the view range; a range grows the view range by its duration; it grows the working range by the same duration. Each of the two test files says the other one tests it.
- What is needed: None: tests to write again.
- Tests: 3.
- Source: S15 l.137-138, 267.

#### EPOS-DEFER-270 - Background tint given to the section painter

- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:1069-1079.
- What is missing: Board color, shot color, own color.
- What is needed: None: a stub FSequencerSectionPainter records the tint. Not verified: that the engine class can be derived from a test.
- Tests: 3.
- Source: S15 l.351; AUD.

#### EPOS-DEFER-271 - Camera cut priority rule of FindCameraCutComponentRecursive is dead code

- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:426-443; Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.cpp:84-96.
- What is missing: Row then overlap-priority between several camera cut sections: the track keeps one section.
- What is needed: User decision: remove the rule or keep it untested.
- Tests: 0.
- Source: S15 l.839.

#### EPOS-DEFER-272 - Test-side residue of EposTracksEditor

- Location: Source/EposEditor/EposTracksEditor/Private/Tests/EposTracksEditorTestUtils.h, EposTracksEditorDrivenTestUtils.h:75-92, Tests/Driven/*.cpp (38 tests), Tests/Access/EposTracksEditorTestAccess_KeyThumbnailSection.h.
- What is missing: Selection history fixture copied 5 times, 3 skip helpers, 3 recorders; unused access header and wrappers; duplicate clone tests; driven tests with fixed delays (79 uses); several tests never reviewed; -SCCProvider=None missing from the documented test command.
- What is needed: None in production: one single-writer pass on the fixture headers.
- Tests: 0.
- Source: S15 l.449-1131 (review notes); S16 l.1203, 1209.

#### EPOS-DEFER-273 - More behaviors waiting for a user decision (no bug id)

- Location: Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/MetaChannelProxy.cpp:37 (FMetaChannel::CreateFromTime), :242 (range built from ( iTime +/- iTolerance ).GetFrame()); Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:947 (ShotSequenceTools::MoveAndScaleActor).
- What is missing: CreateFromTime with two meta keys at the same distance of the time: the first in map order wins, so the result depends on the order of a TMap (1); CreateFromTime with a sub-frame time: the bounds of the search are truncated to a frame, the expected key is not derivable with certainty (1); MoveAndScaleActor with a negative distance, which puts the actor behind the camera: no rule says whether it is refused (1). The existing tests use one closest key, whole frames and positive distances.
- What is needed: User decision on the wanted behavior; no production change to write the tests.
- Tests: 3.
- Source: S15 l.193, 320-321.

#### EPOS-DEFER-274 - BoardSequenceTools::RenameBinding: label of the actor bound in the shot of the section

- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:134 (BoardSequenceTools::RenameBinding), :157 (ShotSequenceTools::RenameBinding, sequence overload).
- What is missing: Under a board only the name of the binding is asserted (ToolsCommon.RenameBindingOfBoardSectionGivesTheNewNameToTheBindingOfTheShotOfTheSection). The label of the bound actor is asserted on a root shot only (ToolsCommon.RenameBindingGivesTheNewNameToTheLabelOfTheBoundActor).
- What is needed: No production change: a board fixture whose shot possesses a spawned or level actor.
- Tests: 1.
- Source: S15 l.283.

### EposSequenceEditor (22 entries, 153 tests)

#### EPOS-DEFER-275 - Library tests waiting for a fixture or a first run

- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp (SelectKeys, GetSelectedKeys, PlayTo :1022, CreateCameraWithAnimation / CreateAnimation, SetGlobalPosition :852-859, SetLocalPosition :928-934); Source/EposEditor/EposSequenceEditor/Private/Export/ExportConverter.cpp:81.
- What is missing: Positive paths of the key functions (4, partly EPOS-BUG-067 / 068); PlayTo / IsPlaying (2); iSpawnable false for board and shot (4); take display name (1); SetGlobalPosition and SetLocalPosition with the unit TickResolution and a position of type Time, MarkedFrame or Timecode (6, three types for each function: today the value in displayed frames is used as ticks, 0.5 s gives the tick 12 instead of 12000; EPOS-BUG-365 / 370 / 374 / 381); shot getters on a non-Epos Sequencer (2); cut outside the range of its timeline section (1); actor to move after a Tick (1).
- What is needed: None in production to write them: keyed fixture, latent tests, and the decision on the unit of the positions (EPOS-BUG-365 and its copies). The Timecode read back by the getters is in EPOS-DEFER-189.
- Tests: 21.
- Suspected bugs on the path: EPOS-BUG-067, EPOS-BUG-068, EPOS-BUG-365, EPOS-BUG-370, EPOS-BUG-374, EPOS-BUG-381.
- Source: S16 l.168-171, 179-182, 197-198, 213-216, 231, 722, 733, 767, 776, 813; HDR.

#### EPOS-DEFER-276 - Behaviors unproven headless or needing a rule decision

- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorToolkit.cpp:396, :405; ToolkitHelpers.cpp:226; Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1622; Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:1923, :2082; Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:179, :202.
- What is missing: Map change cleans the spawned objects; CreatePropertyTrack guards (EPOS-BUG-503: two null dereferences in a function without production caller, assertable only once guards exist; the wrapper exists); OnGlobalTimeChanged branches; piloting branch without camera; desired viewport size; GetUIData texts; closed viewport (EPOS-BUG-129); create functions without Sequencer.
- What is needed: None identified: a session which can build and run, or a user decision on the rules.
- Tests: 18.
- Suspected bugs on the path: EPOS-BUG-129, EPOS-BUG-503.
- Source: S16 l.714, 734, 752-753, 757, 764-765, 800, 811-815.

#### EPOS-DEFER-277 - Subsystem clipboard and paste round trips

- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorSubsystem.cpp:522-626 (Copy / Paste Sections, Tracks, Bindings), :141 (RaisePasteErrors), :468-489 (CopyFolders with three texts, engine call :489), :507-509, :546-548, :585-587, :640-642 (the four Paste functions read the clipboard when the text is empty).
- What is missing: Paste with an empty text reads the clipboard, or pastes nothing, as decided (4, one per Paste function: EPOS-BUG-404); Copy writes the clipboard (1); round trips of sections, tracks, bindings and FixActorReferences on real content (4); the objects text and the tracks text returned by CopyFolders for a folder holding a binding and a track, each text holding its own kind (2: EPOS-BUG-397 is withdrawn in the text of EPOS-BUG-404, the order was checked against SequencerUtilities.h, so only the fixture with content is missing).
- What is needed: None in production: a fixture with content, and the decision on EPOS-BUG-404 for the four Paste tests.
- Tests: 11.
- Suspected bugs on the path: EPOS-BUG-397, EPOS-BUG-404.
- Source: S16 l.241-245; P2 l.102; HDR.

#### EPOS-DEFER-278 - Library setters whose engine code saves the ini of the user

- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1004 (SetLoopMode), :1597-1617 (SetSelectionRangeStart / SetSelectionRangeEnd), :1803-1810 (IsTrackFilterActive), :1817-1839 (SetTrackFilterActive; :1812-1817 is the deprecated forwarder), :1900-1936 (custom colors).
- What is missing: SetLoopMode round trip (1); track filter activation, match, custom text filter, round trip (4); colors set, set for several, random, deleted, read back (5). Once EPOS-BUG-375 is decided: SetSelectionRangeStart on an empty selection range with another loop mode leaves the loop mode of the user, or switches it, as decided (1; FSequencer::SetSelectionRange switches the loop mode, which is saved; the existing tests preset the loop mode to avoid the write). Once EPOS-BUG-390 is decided: a custom text filter set active by its name is reported active by IsTrackFilterActive (1, today false; the case half of the first text was refuted by the engine code, which ignores the case, and the text of the bug was corrected in EposSuspectedBugs.md on 2026-12-23).
- What is needed: Either a test-side guard restoring the ini section (user decision), or the write routed through an indirection owned by the plugin (then mechanic change).
- Tests: 12.
- Suspected bugs on the path: EPOS-BUG-375, EPOS-BUG-390.
- Source: S16 l.212, 227, 230; AUD.

#### EPOS-DEFER-279 - Viewport commands and preset menus through the public command list

- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:981, :992 (mapped :1006-1014), :1747 (CreateCommandList), :2118-2168; SStoryboardLevelViewport.h:215 (GetCommandList, public).
- What is missing: Overlay commands (4): primary picks its overlay, Disabled clears it, toggle enables then disables a frame. Rotation / zoom (6): each menu lists +10 / -10 then its presets; a rotation preset and a zoom preset command; +10 adds 10 degrees; the check of a preset follows the rotation.
- What is needed: None in production: the command list is public and a live viewport comes from FTestViewportWidgetOpenedEditor. The rotation names touch EPOS-BUG-071.
- Tests: 10.
- Suspected bugs on the path: EPOS-BUG-071.
- Source: S16 l.127, 133, 698, 1166.

#### EPOS-DEFER-280 - Paint data read from the element list: camera bounds and transport range

- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewportCameraBounds.cpp:23, :37; Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardTransportRange.cpp:175, :233.
- What is missing: Camera bounds (5): four shading boxes around the visible area, corner triangles clipped, no box on a side out of the viewport, nothing with a zero size, HUD only when piloting. Transport range (5): mark range span, play marker, playback range and progress boxes, mark positions, grouping of close marks (waits for EPOS-BUG-136).
- What is needed: None expected: call the public OnPaint and read the FSlateWindowElementList, as the FilmOverlays tests do. To prove by a run under -nullrhi. Fallback: extract functions returning the geometry (mechanic).
- Tests: 10.
- Suspected bugs on the path: EPOS-BUG-136.
- Source: S16 l.109-110, 348-349, 688-689; AUD.

#### EPOS-DEFER-281 - Tests left to write with an existing fixture

- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorModule.cpp:126-135; Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:66, :106; Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:1191-1193, :2754, :2803.
- What is missing: Content of the 'CinematicsOdyssey' menu section (1); transform defaults of CreateTrack with the setting on and off (2, EPOS-BUG-257 only asks whether the dependency is wanted); NotesAsOverlay visibility follows its setting (1); undo and redo of a committed focal length (2; EPOS-BUG-524: these two tests were dropped from the driven file because the transaction was not always in the history when they ran after the Sequencer tool bar tests, cause not found: they need a run order check first); camera lock button on a shot with a camera cut (2, check EPOS-BUG-333 first); click on 'Odyssey Viewport' in the viewport type menu and back (2, EPOS-BUG-347).
- What is needed: No production change.
- Tests: 10.
- Suspected bugs on the path: EPOS-BUG-257, EPOS-BUG-333, EPOS-BUG-347, EPOS-BUG-524.
- Source: S16 l.822, 913, 1113, 1121, 1160, 1163, 1207.

#### EPOS-DEFER-282 - Integration tests never written because the expected value needs a first run

- Location: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:114; Source/EposEditor/EposNamingConvention/Private/NamingConvention.cpp:349; Source/Epos/EposMovieScene/Private/EposMovieSceneSequence.cpp:12.
- What is missing: Camera and animation spawned again after save and reload; name of a second camera in another shot; possessable camera and animation under a board; undo of the clone of an empty shot; export panels after reload; panel count of a tool-created animation; time moved into a hole under a locked viewport; answer of an opened Sequencer to an undo (2).
- What is needed: No production change: write, run once, keep only if it fails under a mutation.
- Tests: 9.
- Suspected bugs on the path: EPOS-BUG-264, EPOS-BUG-265, EPOS-BUG-275.
- Source: P2 l.28, 49-52, 88, 102, 116, 144-147, 245.

#### EPOS-DEFER-283 - Customization tests waiting for a fixture or a run

- Location: Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:488, :506, :1622; Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:1257.
- What is missing: GotoPrevious / NextAnimationCut commands for board and shot (4); three OnGlobalTimeChanged branches (3).
- What is needed: None in production: document the cell layout of the fixture; try the selection branches on the real toolkit.
- Tests: 7.
- Source: S16 l.274-280, 764.

#### EPOS-DEFER-284 - Scroll bars of the storyboard viewport

- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:2194 (UpdateScrollBars), :2225, :2267, :2275 (public); SStoryboardLevelViewport.h:430-431 (private scroll bar members).
- What is missing: Thumbs centered without pan; a pan moves the thumb, clamped; scrolling a bar sets the pan on that axis only; round trip.
- What is needed: None required: the four functions are public and the scroll bars can be found in the widget tree. FTest accessors to the two scroll bars are an optional light exposure. Give a non-zero widget size first.
- Tests: 5.
- Source: S16 l.1167; AUD.

#### EPOS-DEFER-285 - Viewport tests needing the host layout or a keyed fixture

- Location: Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:473, :1661; Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardTransportRange.cpp:77-126.
- What is missing: Active viewport; GetFOV with zoom; snapping to a key; to a section bound; clamp to the scrubbing range.
- What is needed: None in production: real toolkit fixture, keyed fixture, user decision on the ini residue.
- Tests: 5.
- Source: S16 l.8, 125, 350-353, 373-378, 791.

#### EPOS-DEFER-286 - 'Convert Selected Binding(s) To...' entry of the binding context menu

- Location: Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1293 (bShowConvert :1306, sub-menu :1429); Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:965 (:1104).
- What is missing: The entry is offered only for a root binding with a valid conversion.
- What is needed: None required: the right click on a binding row is already driven. Optional: extract the decision into a shared predicate for Core tests (mechanic).
- Tests: 4.
- Source: S16 l.72, 281, 675; AUD.

#### EPOS-DEFER-287 - Editor policy of FindScriptableMovieScene

- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorScriptingAccess.cpp:27 (policy :39-59).
- What is missing: Sequence hidden by the path filter, read-only folder, owning asset of an embedded sequence, transient package.
- What is needed: A test guard saving and restoring the permission lists, or the policy check injected (then mechanic change).
- Tests: 4.
- Source: S16 l.239.

#### EPOS-DEFER-288 - Dead or unused production code met by the tests

- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorCommands.cpp:163 (UnmapActions); Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/FilmOverlays.cpp:1026 (SFilmOverlayOptions::BindCommands, only call commented at SStoryboardLevelViewport.cpp:222-225); SStoryboardLevelViewport.cpp:1923 (NoteSettingsGetMenuContent); Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:1346-1422 (transform handlers, reader empty at Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:983-987); Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:197, :226; Source/EposEditor/EposSequenceEditor/Private/EposSequenceToolbarHelpers.cpp:38; Source/EposEditor/EposSequenceEditor/Private/Render/EposSequenceRenderHelpers.cpp:27.
- What is missing: No test is wanted on dead code. If the code is wired again: UnmapActions (1, EPOS-BUG-421), overlay shortcuts (3, EPOS-BUG-467). The shot handlers and the note settings menu give 0 while dead (3 and 4 if restored).
- What is needed: User decision: remove or wire. EPOS-BUG-505 / 506 concern the same handlers.
- Tests: 4.
- Suspected bugs on the path: EPOS-BUG-421, EPOS-BUG-467, EPOS-BUG-505, EPOS-BUG-506.
- Source: S16 l.73, 104, 120, 271, 363, 929, 1059, 1112, 1134.

#### EPOS-DEFER-289 - Written files checked without image comparison

- Location: Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFExporter.cpp:54; Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/ExportImageSequenceExporter.cpp:28.
- What is missing: Page count and orientation read back from the PDF (2); alpha 255 and bars outside the constrained rectangle on the exported images (2).
- What is needed: None: tests to host in the -RenderOffScreen run. Not run: whether the exporters work off screen.
- Tests: 4.
- Source: AUD.

#### EPOS-DEFER-290 - Export / PDF under a root which is not an Epos sequence

- Location: Source/EposEditor/EposSequenceEditor/Private/Export/ImageSequence/ExportImageSequenceNamingFormatter.cpp:29; Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFBlueprintLibrary.cpp:33.
- What is missing: Root Epos sequence id, panel frame converted to the board, notes of the panel under a Level Sequence root.
- What is needed: No production change: a shared fixture with a Level Sequence root. The expected values depend on EPOS-BUG-210.
- Tests: 3.
- Suspected bugs on the path: EPOS-BUG-043, EPOS-BUG-210.
- Source: S16 l.79, 295, 311, 773.

#### EPOS-DEFER-291 - Playback context: playback client, PIE world

- Location: Source/EposEditor/EposSequenceEditor/Private/Misc/EposSequenceEditorPlaybackContext.cpp:31, :115, :133-139.
- What is missing: A previewing actor is returned as client; CanPreview false is filtered; the PIE world is preferred while playing.
- What is needed: No production change: a test actor UCLASS (the first of the test folders); PIE needs a latent test.
- Tests: 3.
- Suspected bugs on the path: EPOS-BUG-081.
- Source: S16 l.61, 259-260, 758.

#### EPOS-DEFER-292 - Toolkit: tab, bring to front, save

- Location: Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorToolkit.cpp:323 (SaveAsset_Execute), :385 (BringToolkitToFront).
- What is missing: Tab opened; brought to front; asset saved.
- What is needed: None identified: driven tests on the real toolkit, an Assets test for the save.
- Tests: 3.
- Source: S16 l.10, 256, 258.

#### EPOS-DEFER-293 - Modal windows answered from the modal loop tick

- Location: Source/EposEditor/EposSequenceEditor/Private/Export/ExportDialog.cpp:403, :466; Source/EposEditor/EposSequenceEditor/Private/Render/EposSequencePipelineRenderer.cpp:52.
- What is missing: A sequence with an opened Epos editor opens the export window; Escape in the render options makes RenderMovie add no job.
- What is needed: None in production: the helper answering a modal exists only in the InteractiveStoryboardBoardEditor tests; bring it to the Epos tests.
- Tests: 2.
- Source: AUD.

#### EPOS-DEFER-294 - Test-side residue of EposSequenceEditor (not verified against the code for the integration review status)

- Location: Source/EposEditor/EposSequenceEditor/Private/Tests/EposSequenceEditorTestUtils.h:128-228, :854, :946, :1183, :1292; EposSequenceEditorDrivenTestUtils.h:99-111, :230; EposSequenceEditorIntegrationTestUtils.h:152, :221, :663; Tests/Access/*.h.
- What is missing: User configuration: test Sequencer sections and level viewport type switches written in EditorPerProjectUserSettings.ini (EPOS-BUG-347, 521); Selection / SelectionOutline show flags of the level viewports restored by the integration fixture only, not by FTestSequenceEditorToolkit nor FTestEditorWorldScope (EPOS-BUG-526); the config guard flushes the user ini and cannot protect the Epos settings (config=Odyssey). Isolation: FTestSelectionHistory not used by six test files. Cleanup: unused wrappers and two orphan access headers, copies of the 'no library Sequencer' guard, FTestBareSequencer in the prototype block, CreateWithoutCell missing, fixed delays, 9 FixtureProofs tests marked to remove, removed ImportThenExport test kept only in the session scratchpad. Host state: 8 'SKIPPED' sites; the lighttable warning test depends on the editor culture; two tool bar tests need bEditWithinLevelEditor in the fixture. Review: scenario tests not reviewed independently; redundant IsCharacterValid override.
- What is needed: None in production: user decisions on the residue, one cleanup pass on the fixture headers.
- Tests: 0.
- Suspected bugs on the path: EPOS-BUG-012, EPOS-BUG-320, EPOS-BUG-347, EPOS-BUG-521, EPOS-BUG-526.
- Source: S16 l.31, 470-495, 604-608, 850-1210 (review notes); P2 l.22-135, 289-316.

#### EPOS-DEFER-295 - Info text of the board tool bar: keywords without test

- Location: Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:579 (FBoardSequenceCustomization::CreateInfoText; the duration part is marked 'TOCHECK' in the code).
- What is missing: {sequence.name} and {subsequence.name} (the display name is owned by the naming convention: wiring only, 2); the three duration keywords, shown through the frame formatter (3); the '.in-storyboard' keywords of a focused inner board, which need a hierarchy with a section offset to discriminate (1). The keywords contested by EPOS-BUG-060 (start offset, time scale, no section under the time) are in EPOS-DEFER-173. Tested today: section count, total of sequences, indices, current / first / last frames.
- What is needed: No production change: a fixture hierarchy whose inner section has a start offset; the duration texts need a first run or a decision on the 'TOCHECK'.
- Tests: 6.
- Suspected bugs on the path: EPOS-BUG-060.
- Source: S16 l.769.

#### EPOS-DEFER-296 - Importer with a panel id read twice, render order by a formatted display name

- Location: Source/EposEditor/EposSequenceEditor/Private/Import/ImportImageSequenceImporter.cpp:189-225 (shots and panels added from the ids read in the file names); Source/EposEditor/EposSequenceEditor/Private/Render/EposSequenceRenderHelpers.cpp:54-58 (sort by display name).
- What is missing: Two files of one shot giving the same panel id: the last file silently replaces the path of the first, the wanted behavior is not specified (1, user decision; EPOS-BUG-445). Shot sections of the render level sequence ordered by a display name formatted through the naming convention (valid name elements): the existing test (Render.ShotSectionsAreOrderedByDisplayName) mixes one board and one shot with plain names (1, writable now). The order of two equal display names is EPOS-BUG-453 / 458, see EPOS-DEFER-177.
- What is needed: No production change: one user decision and one fixture with name elements.
- Tests: 2.
- Suspected bugs on the path: EPOS-BUG-445.
- Source: S16 l.326, 342.

## Suspected bugs holding no deferred test

Bugs of EposSuspectedBugs.md which hold no deferred test of their own. These rows are not entries: they have no EPOS-DEFER identifier and no count. Status: 'no test' = nothing a test could assert once the bug is decided (comment, naming, dead code, performance, object lifetime, state not reachable, or not automatable); 'duplicate of EPOS-BUG-NNN' = the same text is written twice in the bug list, the reason names where the other id is; 'fixed' = already fixed in the code (none today); 'pinned by an existing test' = an existing test asserts the current, contested behavior, so the decision changes that test and holds no new one. The reasons were checked against the code by reading, not by a run.

### EposActors (1 bugs)

| Bug id | Location | Status | Reason |
|---|---|---|---|
| EPOS-BUG-006 | Source/Epos/EposActors/Private/ScalingComponent.cpp:21 (function at :22-23) | no test | Comment only: stale '//static' above the virtual const member ComputeScaleWithScaleAndMargin (checked, still at line 21). No behavior at stake; the function itself is already tested (EposTracksEditorCore_Actors_Tests.cpp:379). |

### EposSequence (6 bugs)

| Bug id | Location | Status | Reason |
|---|---|---|---|
| EPOS-BUG-197 | Source/Epos/EposSequence/Private/Board/BoardSequence.cpp:70-72 | no test | Performance only (pair copied at :70 and value copied again at :72 in the PostLoad loop), no functional effect. |
| EPOS-BUG-199 | Source/Epos/EposSequence/Private/Shot/ShotSequence.cpp:668-669 (track array copied again at :671) | no test | Performance only (the binding array, then each binding, copied on every Resize); no functional effect. The results of Resize are asserted by the six ShotSequence.Resize* tests (EposTracksEditorCore_ShotSequence_Tests.cpp:850-960). |
| EPOS-BUG-200 | Source/Epos/EposSequence/Private/Shot/ShotSequence.cpp:388-392 (log at :390; silent refusals at :383-386, :410-414, :434-437) | pinned by an existing test | Odyssey.Epos.Sequence.ShotSequence.CreatePossessableFailsWithoutMovieScene (EposTracksEditorCore_ShotSequence_Tests.cpp:539, AddExpectedError( "has no movie scene", Contains, 1 ) at :553) asserts the current, contested behavior (an Error logged on LogTemp). The same message of the board (BoardSequence.cpp:265) is pinned by the board test at EposTracksEditorCore_BoardSequence_Tests.cpp:661. If the decision makes the refusal silent or changes the message, these tests must be updated; no new test is held. |
| EPOS-BUG-205 | Source/Epos/EposSequence/Private/Board/BoardHelpers.cpp:161-163 | no test | Dead code: the 'break' when the parent has no section for the child cannot be reached, since FindParent (:46-78, match at :72) and FindParentSectionOfSequence (:84-102, match at :97) search the same board track for the same sub-sequence by GetFullName. No wrong result; nothing to assert. |
| EPOS-BUG-528 | Source/Epos/EposSequence/Private/Board/BoardHelpers.cpp:187-199 (SetRange :189, OrganizeSections :196, Resize :199); track path Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardTrack.cpp:229-242 (SectionResized :237, ArrangeSections :238), :350-380 (ArrangeSections) | no test | Not observable: ArrangeSections gives the rows from the order of the sections only (row 0, or (row of the first + index) % 2, :361-378), and a resize of the parent section does not change that order, so calling it or not gives the same rows. The missing Sequencer notification has no state to read from the runtime module. Low confidence, by reading only ('to confirm whether it matters'); the header of the ResizePropagation tests says the chain never reads the row of a section. No entry of EposTestsDeferred.md describes it. |
| EPOS-BUG-535 | Source/Epos/EposSequence/Private/Board/BoardSequence.cpp:369-389 (UBoardSequence::IsTrackSupportedImpl); Source/Epos/EposSequence/Private/Shot/ShotSequence.cpp:503-523 (UShotSequence::IsTrackSupportedImpl) | pinned by an existing test | Odyssey.Epos.Integration.ModuleWiring.SequencerOfABoardHasTheEditorOfTheAnimationTimelineTrackOfItsShots (EposSequenceEditorCore_IntegrationModuleWiring_Tests.cpp:183) asserts that a Sequencer opened on a board gives an editor for a UOdysseyAnimationTimelineTrack, with the comment that a board declares no support for it. It asserts the current result, which is not contested: the bug is a design fragility (the timeline, transform and property track classes are absent from both lists, confirmed), not a present defect. Only the animation case is pinned; the transform and property track editors have no such test (2 tests writable today, not held by the bug). |

### EposTracks (4 bugs)

| Bug id | Location | Status | Reason |
|---|---|---|---|
| EPOS-BUG-222 | Source/Epos/EposTracks/Public/Helpers/SectionsHelpersMove.h:11-24 (constructor declared :23, defined in Source/Epos/EposTracks/Private/Helpers/SectionsHelpersMove.cpp:12) | no test | Link-time limit, not a runtime behavior: FMoveResult has no EPOSTRACKS_API (the class SectionsHelpersMove at :26 has it), so another module cannot default-construct it. A test cannot assert an export; the tests get the struct from GetMoveInfo. |
| EPOS-BUG-223 | Source/Epos/EposTracks/Private/Helpers/SectionsHelpersMove.cpp:75 (iSection unused in FixMoveSections), :184 (iMoveResult unused in FixPostMoveSections); caller Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardTrack.cpp:266-267 | no test | Dead parameters, no wrong result. Line of the caller moved from 275 to 266 (GetMoveInfo) / 267 (FixMoveSections). |
| EPOS-BUG-231 | Source/Epos/EposTracks/Private/CinematicBoardTrack/MovieSceneCinematicBoardTrack.cpp:110-123 (Sections.Remove at :112, SectionAddedOrRemoved at :120) | no test | Cost only. On a board in its usual state Sort / Organize / Arrange and UBoardSequence::SectionAddedOrRemoved (ResizeParentSequenceRecursively, BoardSequence.cpp:507) give the same state again, so no result differs whatever is decided. A difference would only show from a state the production never leaves (playback range out of step with the sections), which is not the behavior contested by the bug. |
| EPOS-BUG-245 | Source/Epos/EposTracks/Private/SingleCameraCutTrack/MovieSceneSingleCameraCutTrack.cpp:159-163 (versus :139-141 and :154-156) | no test | Not observable: UShotSequence::SectionAddedOrRemoved (ShotSequence.cpp:728) only calls BoardHelpers::ResizeParentSequenceRecursively, which depends on the playback range of the shot and not on the camera cut section, so the missing call changes no result. The emptying is asserted by Odyssey.Epos.Tracks.SingleCameraCut.RemoveAllAnimationDataEmptiesTrack. Consistency of the code only. |

### EposPattern (2 bugs)

| Bug id | Location | Status | Reason |
|---|---|---|---|
| EPOS-BUG-050 | Source/EposEditor/EposPattern/Private/SPatternTextBox.cpp:30 (use of _KeywordLabels[i] at :36) | no test | Typo in a check() (Keywords.Num() compared with itself, still present at :30). The only input that shows it is a caller giving fewer labels than keywords, a programmer error whose corrected result is a fatal check: a test cannot assert it without aborting the editor. The seven SNew sites (NamingConventionSettingsCustomization.cpp:90, :201, :325, :447; ExportImageSequenceSettingsCustomization.cpp:105; ImportImageSequenceSettingsCustomization.cpp:92; EposSequenceEditorSettingsCustomization.cpp:87) fill the three arrays together (read in full for the import one only). No test names SPatternTextBox under Private/Tests (EPOS-DEFER-058 / EPOS-DEFER-059). |
| EPOS-BUG-051 | Source/EposEditor/EposPattern/Public/PatternKeywordList.h:74 | no test | Latent, not observable: the macro still hashes the literal text 'decltype( iValueName )::iValueName', but the 48 value names passed to ENUM_UNIQUE_ID in Source are all distinct (checked by script), so no two ids collide today. Compile-time constant: nothing a test can make fail until such a name is added. |

### EposNamingConvention (2 bugs)

| Bug id | Location | Status | Reason |
|---|---|---|---|
| EPOS-BUG-053 | Source/EposEditor/EposNamingConvention/Public/EposNamingConventionBlueprintLibrary.h:23-25 (comment), :26-27 (function) | no test | Comment only: copy-pasted doc comment ('Open a board sequence asset') on GenerateNoteAssetPathName. The function is not contested by this bug. The function is tested by Odyssey.Epos.Integration.Notes.Assets.NamingLibraryPutsANewNoteInThePrivateFolderOfTheOpenedStoryboard (EposSequenceEditorAssets_IntegrationNotes_Tests.cpp:151, call at :168), so it was removed from EPOS-DEFER-255. |
| EPOS-BUG-536 | Source/EposEditor/EposNamingConvention/Private/EposNamingConventionModule.cpp:83-85 (Camera, Shot, Board unregistered; Animation registered :62-64 and never unregistered) | duplicate of EPOS-BUG-047 | Same defect, same file and lines as EPOS-BUG-047 (the animation customization is never unregistered), cited on EPOS-DEFER-256. No extra test. |

### EposTracksEditor (14 bugs)

| Bug id | Location | Status | Reason |
|---|---|---|---|
| EPOS-BUG-168 | Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionAnimations.cpp:1140 (member at :1127; class SCinematicBoardSectionAnimationTimelineKeys has no destructor) | no test | Memory leak (FSlateBrush allocated with new at :1140, never deleted), still present: not observable by a test. Same rule as the brushes of EPOS-BUG-161 in EPOS-DEFER-141 ('a leak without observable: not counted'). |
| EPOS-BUG-172 | Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionAnimations.cpp:3373-3374 | no test | Type naming only: STableRowAnimation derives from STableRow<TSharedPtr<FString>> while the list holds TSharedRef<FMovieScenePossessable>; the row only overrides the double click (:3376-3378) and never reads its item, so no behavior differs. |
| EPOS-BUG-174 | Source/EposEditor/EposTracksEditor/Private/CinematicBoardWidgets/SCinematicBoardSectionThumbnails.cpp:899-907; Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.h:195 (mRootPainter; set at CinematicBoardSection.cpp:1083, read at :1065) | no test | Not automatable: the pointer is only read inside the widget OnPaint, so the case needs real painting in a wrong call order, and the result is a dangling or null dereference (crash), which a test cannot assert. No test names GetRootPainter. Header line moved from 188 to 195. |
| EPOS-BUG-248 | Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardSection.cpp:1415-1427 (Modify at :1421, transaction at :1423) | pinned by an existing test | Odyssey.Epos.TracksEditor.BoardTrackEditor.Undo.UndoOfSectionRenameRestoresThePreviousName and ...Undo.RedoOfSectionRenameGivesTheNewNameAgain exist (EposTracksEditorUndo_BoardTrackEditor_Tests.cpp:148, :181) and assert the result of the undo / redo of 'Set Board Name', the current uncontested behavior. The place of the Modify call is not observable; both test files cite the bug in their header (Core :101, Undo :43). The bug list still gives the old lines 1410-1412. |
| EPOS-BUG-263 | Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:242-257 (SpawnAndBindCamera :232; SpawnCamera null return at :193-194, dereference at :256) | no test | Not automatable: the null return of UWorld::SpawnActor cannot be provoked from a test, and the result would be a crash. Same family as EPOS-BUG-143, for which EPOS-DEFER-124 already says the spawn failure cannot be provoked. Code unchanged. |
| EPOS-BUG-270 | Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:67 (dead local), :748-749, :818-819, :877-878, :945-946 (conversions given to PilotCamera :761, CanPilotCamera :831, EjectCamera :890, CanEjectCamera :958) | no test | Dead code and unused parameters: 'inner_frame' at :67 is never read, and the four Shot functions never read iFrameNumber, so the conversions change no result. The conversion at :414 cited by the bug is used (SnapCameraToViewport :415) and is not part of the defect. |
| EPOS-BUG-271 | Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:556-584 (Cast to UMovieScene3DTransformSection at :541) | no test | Not reachable: the indexed section is a UMovieScene3DTransformSection (:541-544), whose channel proxy always holds its 9 double channels, so no test input gives fewer than 6. Defensive check only. The reading side (EPOS-BUG-019) is held by EPOS-DEFER-086 for the order of the times. |
| EPOS-BUG-309 | Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteTrackEditor.cpp:205 (OnDrop :189; 'Drop Assets' transaction opened before the loop on the assets :213-234) | no test | Not observable: when no dragged asset is a note nothing is modified under the transaction (BeginKeying / EndKeying only set static keying state), so the transaction holds no record and the engine removes it when it ends (UTransBuffer::End pops a transaction whose IsTransient() is true, EditorTransaction.cpp:1396-1399, FTransaction::IsTransient :582-594). 'No Drop Assets transaction in the undo history' is therefore already true today and stays true after any fix: the bug contests no assertion. (An uncontested test of that fact could be added to OnDropOfAssetsWithoutNoteAddsNothing's family, independently of the bug.) |
| EPOS-BUG-317 | Source/EposEditor/EposTracksEditor/Private/Settings/EposTracksEditorSettings.cpp:45-52 (PostEditChangeProperty) versus :70 (UpdateValues :67) | pinned by an existing test | Odyssey.Epos.TracksEditor.Settings.EditedMaximumFocalLengthLowersMinimum (EposTracksEditorCore_FiltersSettings_Tests.cpp:895) asserts the current, contested behavior (minimum 50 lowered to 20); the other repair is pinned by Settings.UpdateValuesRaisesMaximumFocalLengthToMinimum (:647) and EditedMinimumFocalLengthRaisesMaximum (:919). If the user decides one single repair, EditedMaximumFocalLengthLowersMinimum is changed; no new test. |
| EPOS-BUG-324 | Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:340 (iFrameNumber commented out) and :371-383 (frame 0 hard-coded at :371 and :383) | pinned by an existing test | Odyssey.Epos.TracksEditor.ToolsCamera.CreateCameraCutStartsTheNewCutAtTheStartOfTheShot (EposTracksEditorCore_ToolsCamera_Tests.cpp:3261) asserts the current, contested behavior: the cut starts at frame 0 whatever the frame given. If the user decides the frame must be used, that test is removed or reversed; no new test. |
| EPOS-BUG-334 | Source/EposEditor/EposTracksEditor/Private/CinematicBoardTrack/CinematicBoardTrackEditor.h:163 and CinematicBoardTrackEditor.cpp:357-366 (FindOrCreateSubTrack; commented-out callers :422, :791) | no test | Dead code, verified: non-virtual redeclaration whose only two callers are commented out; the base class calls its own version. The wrapper FCinematicBoardTrackEditor::FTest::FindOrCreateSubTrack exists (Tests/Access/EposTracksEditorTestAccess_CinematicBoardTrackEditor.h:49-53) but no test uses it; to remove with the function if the user deletes it. |
| EPOS-BUG-337 | Source/EposEditor/EposTracksEditor/Private/NoteTrack/NoteTrackEditor.cpp:569-573 (OnNoteTextCommited; note->Text set at :573 without Modify / MarkPackageDirty) | no test | Not observable: the note was just created by IAssetTools::CreateAsset (ResourceAssetTools.cpp:137), its package is already dirty and the asset is new in the transaction, so a test reads the same state with or without Modify / MarkPackageDirty. The typed text itself is already asserted by NoteTrackEditor.Assets.NoteTextCommittedWithEnterAddsSectionHoldingNoteWithTypedText (EposTracksEditorAssets_NoteTrackEditor_Tests.cpp:120). |
| EPOS-BUG-413 | Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:471-475; Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:354-359 | duplicate of EPOS-BUG-408 | Same text as EPOS-BUG-408 (written twice in the bug list); its behavior is counted on EPOS-DEFER-162. No extra test. |
| EPOS-BUG-537 | Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Animation.cpp:180 ('float focusDistance = 200;', used :181 and :188) | pinned by an existing test | Odyssey.Epos.Integration.CameraAndAnimation.Assets.AnimationOfTheOpenedShotIsSpawned200UnitsInFrontOfTheView (EposSequenceEditorAssets_IntegrationCameraAndAnimation_Tests.cpp:231, assertion :251) asserts the current behavior, with 200 as a literal. To decide, not a defect: if the distance becomes a setting, this test is to rewrite against the setting. Not described by an entry of EposTestsDeferred.md. |

### EposSequenceEditor (63 bugs)

| Bug id | Location | Status | Reason |
|---|---|---|---|
| EPOS-BUG-349 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorToolkit.cpp:213-219 (SetMovieRendererName :218) | no test | Observation 'not a bug of this module', 'not investigated', no production line named. The only production writer of the renderer name is the toolkit (:218; grep of Source outside Tests gives :214 and :218 only), already held by EPOS-DEFER-045 / EPOS-BUG-348. The observation is explained in the header of FTestSequenceEditorToolkit (Private/Tests/EposSequenceEditorTestUtils.h:1985-1994: the editor forces its renderer, the fixture gives the previous name back). Nothing else to assert; the effect is a value saved in the ini of the user. |
| EPOS-BUG-353 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:223-277 (CollapseAnimation :223-236, ExpandAnimation :240-253, IsAnimationExpanded :264-277) | pinned by an existing test | Odyssey.Epos.SequenceEditor.BoardLibrary.IsAnimationExpandedIsFalseWithoutSequencer and BoardLibrary.CollapseAnimationWithoutSequencerLeavesTheKeysAreaShown (Private/Tests/Core/EposSequenceEditorCore_BoardLibrary_Tests.cpp:901, :924) assert the current, contested behavior (a Sequencer is required although only the section is read / written). To revisit if the guard is removed. ExpandAnimation / IsAnimationCollapsed without Sequencer are already counted in EPOS-DEFER-171 under EPOS-BUG-064 (2 tests), which this bug extends. |
| EPOS-BUG-355 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:354-367 (tool check: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:136) | duplicate of EPOS-BUG-350 | Same text as EPOS-BUG-350 (written twice in the bug list); its behavior is counted on EPOS-DEFER-192. No extra test. |
| EPOS-BUG-357 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:191, :197, :214, :218 | duplicate of EPOS-BUG-352 | Same text as EPOS-BUG-352 (written twice in the bug list); its behavior is counted on EPOS-DEFER-192. No extra test. |
| EPOS-BUG-358 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:223-277 | duplicate of EPOS-BUG-353 | Same text as EPOS-BUG-353 (written twice in the bug list), which is listed in this section (pinned by an existing test). |
| EPOS-BUG-363 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:594-602, :541-590; Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools.cpp:157-159 | duplicate of EPOS-BUG-361 | Same text as EPOS-BUG-361 (written twice in the bug list); its behavior is counted on EPOS-DEFER-193. No extra test. |
| EPOS-BUG-371 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:854-856, :930-931 | duplicate of EPOS-BUG-366 | Same text as EPOS-BUG-366 (written twice in the bug list); its behavior is counted on EPOS-DEFER-194. No extra test. |
| EPOS-BUG-372 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:734-742 | duplicate of EPOS-BUG-367 | Same text as EPOS-BUG-367 (written twice in the bug list); its behavior is counted on EPOS-DEFER-195. No extra test. |
| EPOS-BUG-382 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1004-1010, :1597-1617 | duplicate of EPOS-BUG-375 | Same text as EPOS-BUG-375 (written twice in the bug list), which is cited on EPOS-DEFER-278. No extra test. |
| EPOS-BUG-383 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1619-1643 | duplicate of EPOS-BUG-376 | Same text as EPOS-BUG-376 (written twice in the bug list); its behavior is counted on EPOS-DEFER-194. No extra test. |
| EPOS-BUG-384 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1383-1420, :1472-1481, :1508-1551 | duplicate of EPOS-BUG-377 | Same text as EPOS-BUG-377 (written twice in the bug list); its behavior is counted on EPOS-DEFER-196. No extra test. |
| EPOS-BUG-385 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1553-1565, :1132-1161 | duplicate of EPOS-BUG-378 | Same text as EPOS-BUG-378 (written twice in the bug list); its behavior is counted on EPOS-DEFER-196. No extra test. |
| EPOS-BUG-386 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:979-992 | duplicate of EPOS-BUG-379 | Same text as EPOS-BUG-379 (written twice in the bug list); its behavior is counted on EPOS-DEFER-197. No extra test. |
| EPOS-BUG-389 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1803-1810 (IsTrackFilterActive), :1817-1824 (SetTrackFilterActive guard), :1841-1848 (GetTrackFilterNames) | pinned by an existing test | Both sides of the contested policy are asserted as they are today: Odyssey.Epos.SequenceEditor.EposLibrary.WithoutSequencer.ReadersGiveNothing (IsTrackFilterActive false at :287, GetTrackFilterNames empty at :288; Private/Tests/Core/EposSequenceEditorCore_EposLibraryC_Tests.cpp:274) and EposLibrary.SetTrackFilterActive.RaisesAnErrorWithoutSequencer (:639). They assert the current, contested behavior (documented in the header, possibly intended); to revisit if the policy is unified. |
| EPOS-BUG-392 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1765-1795 | duplicate of EPOS-BUG-387 | Same text as EPOS-BUG-387 (written twice in the bug list); its behavior is counted on EPOS-DEFER-198. No extra test. |
| EPOS-BUG-393 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1743, :1773-1775 | duplicate of EPOS-BUG-388 | Same text as EPOS-BUG-388 (written twice in the bug list); its behavior is counted on EPOS-DEFER-194. No extra test. |
| EPOS-BUG-394 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1803-1810, :1817-1824, :1841-1848 | duplicate of EPOS-BUG-389 | Same text as EPOS-BUG-389 (written twice in the bug list), which is listed in this section (pinned by an existing test). |
| EPOS-BUG-395 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1803-1810 (Set: :1817-1838, match :1827-1837) | duplicate of EPOS-BUG-390 | Same text as EPOS-BUG-390 (written twice in the bug list), which is cited on EPOS-DEFER-278. No extra test. |
| EPOS-BUG-396 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorBlueprintLibrary.cpp:1909-1914 | duplicate of EPOS-BUG-391 | Same text as EPOS-BUG-391 (written twice in the bug list); its behavior is counted on EPOS-DEFER-199. No extra test. |
| EPOS-BUG-401 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorSubsystem.cpp:382-391, :407-413; :266-290 | duplicate of EPOS-BUG-398 | Same text as EPOS-BUG-398 (written twice in the bug list); its behavior is counted on EPOS-DEFER-200. No extra test. |
| EPOS-BUG-402 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorSubsystem.cpp:414-426 | duplicate of EPOS-BUG-399 | Same text as EPOS-BUG-399 (written twice in the bug list); its behavior is counted on EPOS-DEFER-200. No extra test. |
| EPOS-BUG-403 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorSubsystem.cpp:476-487, :608-619 | duplicate of EPOS-BUG-400 | Same text as EPOS-BUG-400 (written twice in the bug list); its behavior is counted on EPOS-DEFER-200. No extra test. |
| EPOS-BUG-412 | Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:616, :623 | duplicate of EPOS-BUG-407 | Same text as EPOS-BUG-407 (written twice in the bug list); its behavior is counted on EPOS-DEFER-201. No extra test. |
| EPOS-BUG-414 | Source/EposEditor/EposSequenceEditor/Private/ToolkitHelpers.cpp:502-509 | duplicate of EPOS-BUG-409 | Same text as EPOS-BUG-409 (written twice in the bug list); its behavior is counted on EPOS-DEFER-202. No extra test. |
| EPOS-BUG-416 | Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:80-81; Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:72-73 | no test | Not automatable: the crash needs an editor process without level editor (commandlet, or before the level editor exists); the automation tests run in an editor whose level editor exists and cannot remove it. Code unchanged (levelEditor->AppendCommands without null check; the bug text says Board :79-80, the lines are :80-81). Same text as EPOS-BUG-423. |
| EPOS-BUG-419 | Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:143-150 (registered :107); Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1764-1782 (registered :111-112) | no test | Dead handlers: the three bodies are empty (a pin and comments only), nothing observable to assert whatever the decision (remove or keep). The dangling registration of OnEndScrubbing is EPOS-BUG-054 (EPOS-DEFER-173). EPOS-DEFER-288 (dead code) does not list these handlers; they could be added to its list with 0 test. Same text as EPOS-BUG-426 (not cited either). |
| EPOS-BUG-420 | Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:410, :420, :439, :894; Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:405, :415, :424, :628 | no test | Performance only: the bug text itself says the visibility and CanExecute rules are consistent (they are asserted by BoardCustomization / ShotCustomization.DetachAnimationCommandIsHidden... / IsShown...); the cost is GetSelectedOrAllAttachedAnimationBindings called three times per toolbar poll, not observable by an assertion. The notification raised by CanExecute is EPOS-BUG-059 (EPOS-DEFER-173). Same text as EPOS-BUG-427 (not cited either). |
| EPOS-BUG-422 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceToolbarHelpers.cpp:134-135 | duplicate of EPOS-BUG-415 | Same text as EPOS-BUG-415 (written twice in the bug list); its behavior is counted on EPOS-DEFER-205. No extra test. |
| EPOS-BUG-423 | Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:80-81; Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:72-73 | duplicate of EPOS-BUG-416 | Same text as EPOS-BUG-416 (written twice in the bug list), which is listed in this section (no test). |
| EPOS-BUG-424 | Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1293-1300 (caller CreateObjectBindingContextMenuExtender :1282-1289); Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:965-972 | duplicate of EPOS-BUG-417 | Same text as EPOS-BUG-417 (written twice in the bug list); its behavior is counted on EPOS-DEFER-205. No extra test. |
| EPOS-BUG-425 | Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1639 (OnGlobalTimeChanged :1622, 'moviescene ?' tested :1640) | duplicate of EPOS-BUG-418 | Same text as EPOS-BUG-418 (written twice in the bug list); its behavior is counted on EPOS-DEFER-205. No extra test. |
| EPOS-BUG-426 | Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:143-150 (registered :107, removed :133); Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:1764-1782 (registered :111-112) | duplicate of EPOS-BUG-419 | Same text as EPOS-BUG-419 (written twice in the bug list), which is listed in this section (no test). |
| EPOS-BUG-427 | Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:410, :420, :439, :894 (GetSelectedOrAllAttachedAnimationBindings :195); Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.cpp:405, :415, :424, :628 (function :189) | duplicate of EPOS-BUG-420 | Same text as EPOS-BUG-420 (written twice in the bug list), which is listed in this section (no test). |
| EPOS-BUG-439 | Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFBlueprintLibrary.cpp:33-36, :225-227 | duplicate of EPOS-BUG-435 | Same text as EPOS-BUG-435 (written twice in the bug list); its behavior is counted on EPOS-DEFER-206. No extra test. |
| EPOS-BUG-440 | Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFBlueprintLibrary.cpp:100-124 | duplicate of EPOS-BUG-436 | Same text as EPOS-BUG-436 (written twice in the bug list); its behavior is counted on EPOS-DEFER-206. No extra test. |
| EPOS-BUG-441 | Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFBlueprintLibrary.cpp:158-161; Source/EposEditor/EposSequenceEditor/Private/Export/ExportGlobalSettings.cpp:78 | duplicate of EPOS-BUG-437 | Same text as EPOS-BUG-437 (written twice in the bug list); its behavior is counted on EPOS-DEFER-206. No extra test. |
| EPOS-BUG-442 | Source/EposEditor/EposSequenceEditor/Private/Export/PDF/ExportPDFExporter.cpp:57, :63, :65 | duplicate of EPOS-BUG-438 | Same text as EPOS-BUG-438 (written twice in the bug list); its behavior is counted on EPOS-DEFER-206. No extra test. |
| EPOS-BUG-443 | Source/EposEditor/EposSequenceEditor/Private/Import/SImportPanelTileView.cpp:249-273 (IsBoardEven :250, IsShotEven :263, '!!( i % 2 )' :256, :269, true when not found :259, :272) | duplicate of EPOS-BUG-449 | Same text as EPOS-BUG-449, held by EPOS-DEFER-172 (which board / shot is even: 2 tests). No extra test. |
| EPOS-BUG-451 | Source/EposEditor/EposSequenceEditor/Private/Import/ImportImageSequenceImporter.cpp:197-221 | duplicate of EPOS-BUG-445 | Same text as EPOS-BUG-445 (written twice in the bug list), which is cited on EPOS-DEFER-296. No extra test. |
| EPOS-BUG-452 | Source/EposEditor/EposSequenceEditor/Private/Import/ImportImageSequenceConverter.cpp:40, :48, :63, :95, :118, :144, :169 | duplicate of EPOS-BUG-447 | Same text as EPOS-BUG-447 (written twice in the bug list); its behavior is counted on EPOS-DEFER-207. No extra test. |
| EPOS-BUG-457 | Source/EposEditor/EposSequenceEditor/Private/Render/SRenderOptions.cpp:344 (CreateRaw on the property handle), :572 (&mIsExecutablePathValid given to the customization), pointer kept :61, :88, written :98, read :370 | no test | Object lifetime only (raw delegate, and raw pointer to a member of the widget kept by a customization owned by the details view): a use after free is not observable in a deterministic way, and nothing visible changes while both objects live, so no test can assert anything even once the bug is decided; the fix is structural (shared / weak binding). No test names the symbols. EPOS-DEFER-027 and EPOS-DEFER-077 concern the same file but other behaviors. Code unchanged. Twin: EPOS-BUG-463. |
| EPOS-BUG-463 | Source/EposEditor/EposSequenceEditor/Private/Render/SRenderOptions.cpp:344, :572 | duplicate of EPOS-BUG-457 | Same text as EPOS-BUG-457 (written twice in the bug list), which is listed in this section (no test). |
| EPOS-BUG-474 | Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/FilmOverlays.cpp:1026; Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:224 | duplicate of EPOS-BUG-467 | Same text as EPOS-BUG-467 (written twice in the bug list), which is cited on EPOS-DEFER-288. No extra test. |
| EPOS-BUG-475 | Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/FilmOverlays.cpp:583-590 (SetTint on the shared overlay :588) | duplicate of EPOS-BUG-468 | Same text as EPOS-BUG-468 (written twice in the bug list); its behavior is counted on EPOS-DEFER-212. No extra test. |
| EPOS-BUG-476 | Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/FilmOverlays.cpp:143-144 (Paint :141) | duplicate of EPOS-BUG-470 | Same text as EPOS-BUG-470 (written twice in the bug list); its behavior is counted on EPOS-DEFER-212. No extra test. |
| EPOS-BUG-477 | Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/FilmOverlays.cpp:647-668 (RegisterDefaultOverlays :630, RegisterSafeFrame :650-658, letterbox :663-668; DefaultSafeFrames :519, DefaultLetterBox :522) | duplicate of EPOS-BUG-471 | Same text as EPOS-BUG-471 (written twice in the bug list); its behavior is counted on EPOS-DEFER-212. No extra test. |
| EPOS-BUG-479 | Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.h:74 | no test | Dead declaration: grep over Source/EposEditor finds GetNormalizedOffset only at the declaration, so nothing can be called or observed. |
| EPOS-BUG-482 | Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:916-924 (dereference :920; mInputProcessor created in Construct :937) | no test | Not automatable. Crash path only (null ViewportClient in the destructor of a widget whose Construct never ran). Once guarded, the only possible test is 'destroying a widget never constructed does not crash', which has no assertion with an oracle, and no test builds SStoryboardLevelViewport (it creates a real level viewport). |
| EPOS-BUG-484 | Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:234; Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardViewportSettings.cpp:48; Source/EposEditor/EposSequenceEditor/Private/Styles/EposSequenceEditorStyle.cpp:151 | no test | Naming inconsistency only ('Viewport.settings' vs 'Viewport.Settings'): FName is case-insensitive, no behavior differs. The brush 'Viewport.Settings' is already in Style.StyleHoldsEachBrushTheWidgetsLookUp and Style.ImageOfEachBrushLookedUpExistsOnDisk (EposSequenceEditorCore_SettingsModule_Tests.cpp:1111, :1180). |
| EPOS-BUG-486 | Source/EposEditor/EposSequenceEditor/Private/Settings/EposSequenceEditorSettingsCustomization.cpp:14 | no test | Localization namespace name copied from another file: naming only, no behavior to observe (no colliding key exists today, and a renamed namespace changes no shown text). |
| EPOS-BUG-487 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorModule.cpp:192-193 (early return :186-187, settings created :189); Source/EposEditor/EposSequenceEditor/Private/Styles/EposSequenceEditorStyle.cpp:67, :97, :147, :223 | no test | Not automatable. Not reachable in a test: the code runs from the Odyssey plugin itself, so FindPlugin cannot return null, and the Settings module cannot be absent in the editor of the tests; a guard added by the fix has no observable case. The nominal path is tested (Module.SequencerSettingsSectionEditsTheSettingsOfTheSequencerOfTheEditor, SettingsModule_Tests.cpp:502). |
| EPOS-BUG-488 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorModule.cpp:165-167 (unregistration :170-178) | no test | Not automatable. Not observable in a test: the engine registry has no unregister function and the stale pointers only exist after the module is unloaded, which a test of this module cannot do. The registration is tested (Module.EposSequencesAreSupportedByTheAnimationEditMode, SettingsModule_Tests.cpp:531). |
| EPOS-BUG-490 | Source/EposEditor/EposSequenceEditor/Private/Styles/EposSequenceEditorStyle.cpp:72 | duplicate of EPOS-BUG-485 | Same text as EPOS-BUG-485 (written twice in the bug list); its behavior is counted on EPOS-DEFER-213. No extra test. |
| EPOS-BUG-491 | Source/EposEditor/EposSequenceEditor/Private/Settings/EposSequenceEditorSettingsCustomization.cpp:14 | duplicate of EPOS-BUG-486 | Same text as EPOS-BUG-486 (written twice in the bug list), which is listed in this section (no test). |
| EPOS-BUG-492 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorModule.cpp:192-193 (early return :186-187) | duplicate of EPOS-BUG-487 | Same text as EPOS-BUG-487 (written twice in the bug list), which is listed in this section (no test). |
| EPOS-BUG-493 | Source/EposEditor/EposSequenceEditor/Private/EposSequenceEditorModule.cpp:165-167 | duplicate of EPOS-BUG-488 | Same text as EPOS-BUG-488 (written twice in the bug list), which is listed in this section (no test). |
| EPOS-BUG-494 | Source/EposEditor/EposSequenceEditor/Private/Board/AssetDefinition_BoardSequence.cpp:64-82; Source/EposEditor/EposSequenceEditor/Private/Shot/AssetDefinition_ShotSequence.cpp:64-82 | duplicate of EPOS-BUG-489 | Same text as EPOS-BUG-489 (written twice in the bug list); its behavior is counted on EPOS-DEFER-214. No extra test. |
| EPOS-BUG-507 | Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.cpp:792-803 (static FText :796, returned by reference :802) | no test | Code robustness (reference to a function-static FText): every caller copies the value at once and a return by value changes nothing observable. The text itself is tested (BoardCustomization.LighttableWarningTellsThatTheOdysseyModeIsNotActive, Customizations_Tests.cpp:3074, through CallBoardGetLighttableWarning). |
| EPOS-BUG-508 | Source/EposEditor/EposSequenceEditor/Private/Board/BoardSequenceCustomization.h:123 (assigned .cpp:66, :146); Source/EposEditor/EposSequenceEditor/Private/Shot/ShotSequenceCustomization.h:106 (assigned .cpp:58, :140) | no test | Dead member: mBoardSequence / mShotSequence are only assigned, never read (grep over Board and Shot), so the uninitialized value is not observable. |
| EPOS-BUG-513 | Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/FilmOverlays.cpp:965-989 (GetActiveFilmOverlays), :1013-1024 (SFilmOverlayOptions::GetPrimaryFilmOverlay, operator[] :1020), :580 (attribute stored); FilmOverlays.h:26, :37-40, :59, :119, :122 | no test | Dead code, confirmed by grep: outside FilmOverlays.cpp/.h the two functions are only called by the test access header (Tests/Access/EposSequenceEditorTestAccess_FilmOverlayOptions.h:33, :40); SetFilmOverlays has no caller, no SNew passes .FilmOverlays, and the member is only written at :580 (SFilmOverlay::OnPaint reads the UFilmOverlayToolkit2 registries, :607-617). Nothing to assert once decided: the decision is to remove or keep. The existing tests calling the two functions through SFilmOverlayOptions::FTest (EposSequenceEditorCore_FilmOverlays_Tests.cpp:1374, :1394, :1511, :1547) would go with the dead code, and so would the 2 tests EPOS-DEFER-170 counts for EPOS-BUG-133 (operator[] :1020). |
| EPOS-BUG-519 | Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:2018-2029 (SetTime, clamp reading both optionals :2021 before the 'if( Sequencer )' :2024); OnTimeCommitted :2013-2016; time box handlers :1043-1047 | duplicate of EPOS-BUG-122 | Same defect as EPOS-BUG-122 (SetTime reads an unset TOptional when the viewport has no Sequencer), reproduced with its callstack. EPOS-BUG-122 is on EPOS-DEFER-170, where the test is counted (1): SetTime without Sequencer does nothing and does not assert. The wrapper FTest::SetTime exists. |
| EPOS-BUG-522 | Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:1117-1131 (viewportCameraViewWidget), :1406 (slot of the actor distance row), :1501 (slot of the focal length row) | no test | Row confirmed (one SCheckBox instance put in two slots of the switcher). Widget structure: the switcher arranges only its active slot and the button works; the parent pointer of a widget is not a behavior worth a test, and once two instances exist nothing new is observable beyond the click. The click in the focal length row is tested (Driven.StoryboardViewport.ClickOnCameraLockButtonLocksTheViewportsToTheCameraCuts, :531). The same click in the distance row is not written for another reason (selected animation actor attached to a camera, EPOS-BUG-292: header of the driven file) and is not held by this bug. |
| EPOS-BUG-523 | Source/EposEditor/EposSequenceEditor/Private/StoryboardViewport/SStoryboardLevelViewport.cpp:1438-1442 (focal length box handlers), :2744-2751 (SetCameraFocalLengthInteractive), :2753-2768 (SetCameraFocalLengthCommitted, equality test :2762, transaction :2765), :2770-2787 (SetCameraFocalLength); same wiring for the actor distance box :1324-1328 | no test | Not observable: the interactive call following the commit sets the same focal length again (interactive passes no Sequencer, so no key), and a Modify() outside a transaction records nothing. The comment of Driven.StoryboardViewport.FocalLengthTypedInItsBoxSetsTheFocalLengthOfTheSelectedCamera (:578-581) says the test cannot tell which handler set the value; the committed handler alone is asserted by ViewportWidget.FocalLengthCommittedSetsTheFocalLengthOfTheOnlySelectedCamera (:1769). The undo of the typed value, where a double path could show, is counted in EPOS-DEFER-281 (see EPOS-BUG-524). |

### Outside the Epos modules (engine) (1 bugs)

| Bug id | Location | Status | Reason |
|---|---|---|---|
| EPOS-BUG-525 | Engine: SAssetThumbnail::~SAssetThumbnail reached from SDetailsViewBase::HandlePendingCleanupTimer (MTAccessDetector.h:632 / :552). Plugin context only: Source/EposEditor/EposTracksEditor/Private/Tools/EposSequenceTools_Camera.cpp:44-69 (BoardSequenceTools::CreateCameraWithAnimation), :169-177 and EposSequenceTools_Animation.cpp:461-469 (the tools select the actors they create) | no test | Not automatable and not a plugin behavior: an engine race ensure seen once at the editor tick after a test, not reproduced in 14 later runs. A test cannot assert a non-deterministic ensure of another thread. Only a manual check is left: delete an animation asset whose actor is selected in the details panel. |

## Items dropped at verification

| Item | Reason |
|---|---|
| EposTracksEditor, ShotSequenceTools::CreateNote split into CreateNote and CreateNoteInternal (track and section creation without asset) | Already covered. Only Core duplicates of existing Assets tests would be gained: ToolsNote.Assets.CreateNoteInRootShotAddsOneNoteTrackWithOneSection, ...CoversThePlaybackRangeOfTheShot, ...HoldsANoteWithTheDefaultTextOfTheNoteFactory, CreateNoteOfBoardSectionAddsTheNoteTrackToTheShotOfTheSection; undo and redo by Integration.CrossModuleUndo.Undo.UndoOfCreatedNoteRemovesTheNoteFromTheShot and RedoOfCreatedNoteGivesTheNoteBackToTheShot. |
| EposTracksEditor, enabled state of the edit-note button of SNoteSectionContent | Already covered by Driven.NoteSection.EditButtonIsEnabledForSectionHoldingANote and EditButtonIsDisabledForSectionWithoutNote. Only the opening of the editor stays out (EPOS-DEFER-010). |
| EposNamingConvention, GenerateNoteAssetPathName of the Blueprint library (was counted 1 test in EPOS-DEFER-255) | Already covered by Integration.Notes.Assets.NamingLibraryPutsANewNoteInThePrivateFolderOfTheOpenedStoryboard (Source/EposEditor/EposSequenceEditor/Private/Tests/Assets/EposSequenceEditorAssets_IntegrationNotes_Tests.cpp:151), hosted in the module which can open a Sequencer. It asserts the folder; the name of the note is not asserted. |

