## Guides
This page explains how the visual guides of the painter editor are built: their data, how they are drawn and edited, how strokes snap to them, and the viewport overlays.  

# Table of Contents
- [Overview](@ref guides-overview)
- [Data](@ref guides-data)
    + [Guide tree and folders](@ref guides-tree)
    + [Guide types](@ref guides-types)
    + [Coordinates](@ref guides-coordinates)
    + [Keys and animation](@ref guides-keys)
- [Display](@ref guides-display)
- [Editing](@ref guides-editing)
- [Snapping](@ref guides-snapping)
- [Viewport overlays](@ref guides-overlays)
- [Tests](@ref guides-tests)
- [Adding a guide type](@ref guides-new-type)

# Overview {#guides-overview}
Guides are shapes drawn over a texture or an animation in the painter editor: lines, ellipses, grids, perspectives and reference images.  
Strokes of the drawing tools can snap to them. Guides are editor-only data: they never reach a cooked game.  

The code is split in two modules:
- **OdysseyGuides** (`Source/Iliad/OdysseyGuides`) owns the data and all the geometry: guide classes, keys, paths, segments and overlay geometry. It has no editor dependency, so its geometry is tested without the editor.
- **OdysseyPainterEditor** (`Source/IliadEditor/OdysseyPainterEditor`) owns everything interactive: the Guides panel and timeline section, the HUD drawing, the edit tool, stroke snapping and the viewport overlay menu.

| Concern | Class | Module |
| --- | --- | --- |
| Storage | UOdysseyPainterEditorGuideTree, UOdysseyPainterEditorGuideFolder | OdysseyGuides |
| Guide data | UOdysseyPainterEditorGuide and its subclasses in `Public/Shapes` | OdysseyGuides |
| Geometry | FOdysseyPainterEditorGuidePath, FOdysseyPainterEditorGuideSegment | OdysseyGuides |
| Display | FOdysseyPainterEditorGuideOverlay, FOdysseyPainterEditorGuideVisualizer and its subclasses | OdysseyPainterEditor |
| Editing | UOdysseyPainterEditorGuideEditTool, FOdysseyPainterEditorGuideEditHUD | OdysseyPainterEditor |
| UI | SOdysseyPainterEditorGuidesPanel, FOdysseyPainterEditorGuideDetailCustomization, SOdysseyPainterEditorGuideTimelineNames, SOdysseyPainterEditorGuideTimelineKeys | OdysseyPainterEditor |
| Snapping | FOdysseyPainterEditorStrokeSnapping, FOdysseyPainterEditorPathSnapper | OdysseyPainterEditor |
| Overlays | FOdysseyPainterEditorViewportOverlayGeometry, FOdysseyPainterEditorViewportOverlay | both |

# Data {#guides-data}

### Guide tree and folders {#guides-tree}
UOdysseyPainterEditorGuideTree holds all the guides of an asset:
- on a texture, it is stored as asset user data;
- on an animation, UOdysseyAnimation holds it directly (`GetGuideTree`, `SetGuideTree`).

The tree's `Guides` array is the root level. UOdysseyPainterEditorGuideFolder is a guide without shape, keys or snapping, whose `Children` hold the next level.  
Every guide, at any depth, is instanced beneath the tree, so it is saved, duplicated and undone with the asset.  

Folders do not store their parent: the parent of a guide is found by searching the tree. This keeps a single source of truth when guides are moved between folders.  
Hiding or locking a folder hides or locks everything it contains. `GetVisibleGuides` and `GetExpandedRows` walk the tree with these rules for the viewport and the panel.

### Guide types {#guides-types}
UOdysseyPainterEditorGuide holds what all guides share: `Name`, `Color`, `Opacity`, `Thickness`, `bVisible`, `bLocked` and the `Snapping` mode.  
Each type stores its geometry in a state struct, with one state per key:

| Type | Class | Geometry |
| --- | --- | --- |
| Line | UOdysseyPainterEditorLineGuide | Two points, shown as a segment or as an infinite line (`DisplayMode`) |
| Ellipse | UOdysseyPainterEditorEllipseGuide | Center, radii along its own axes, angle |
| Grid | UOdysseyPainterEditorGridGuide | Origin, cell size, angle, drawn as lines or intersection marks |
| Perspective | UOdysseyPainterEditorPerspectiveGuide | One to three vanishing points with evenly spaced rays, plus optional horizontal and vertical lines |
| Image | UOdysseyPainterEditorImageGuide | Texture asset or image file, center, scale, angle. Strokes never snap to it |

The image guide uses `Opacity` for its image and ignores `Thickness`, which the details panel hides for it.

### Coordinates {#guides-coordinates}
All guide positions are in **texture pixels**, from the top left corner of the texture, not in UV.  
A guide keeps its pixel size when the texture size changes, as a drawing does.  

A guide is not bounded by the texture: its points can lie outside it.  
When a guide is created, `InitializeForTexture` places it relative to the texture size, for example a line across the middle or an ellipse centered on the texture.

### Keys and animation {#guides-keys}
On a texture, a guide has one static state. On an animation, its geometry is keyed by frame:
- each key stores a full state and an interpolation to the next key: `Hold` or `Linear`;
- `CopyStateAt` and `SetStateAt` read and write the geometry at any frame. The details panel uses them, so the same layout edits textures and animations;
- `AddKey`, `RemoveKey`, `MoveKey` and `SetKeyInterpolation` back the guides section of the timeline.

The perspective state always stores three vanishing points, so keys with different counts still interpolate.

# Display {#guides-display}
FOdysseyPainterEditorGuideOverlay is a HUD element of the painter editor viewport. On each draw, it creates one HUD shape per visible guide through the visualizer of the guide's type.  

FOdysseyPainterEditorGuideVisualizer is the editor-side counterpart of a guide type:
- `CreateShape` and `UpdateShape` build its HUD shape from the guide at the current frame;
- `UpdateShape` receives the texture size and the **visible bounds**: the part of the texture space shown in the viewport. Grids, perspectives and infinite lines are drawn to the viewport edges, beyond the texture;
- `UsesStrokeStyle` says whether `Opacity` and `Thickness` apply to the outline. The image guide returns false: its opacity belongs to the image.

The visible bounds come from `FOdysseyPainterEditorGuideOverlay::GetVisibleTextureBounds`, which maps the viewport corners to texture space and takes their bounding box.

# Editing {#guides-editing}
Guides are created, renamed, reordered, grouped in folders, hidden and locked in the Guides panel (SOdysseyPainterEditorGuidesPanel, in the Guides tab).  
The panel supports multi-selection, inline rename, drag and drop in and out of folders, copy and paste, and a context menu. Every change is a transaction.  

Selecting a guide shows its properties in the details panel (FOdysseyPainterEditorGuideDetailCustomization) and enables the guide edit tool (UOdysseyPainterEditorGuideEditTool) in the viewport:
- each visualizer exposes handles, for example the two points and the middle of a line, or the center and radii of an ellipse;
- the ellipse and image guides also have an edit outline, a box around the guide: dragging inside it moves the guide, dragging outside it rotates the guide around its center. The rotation uses `UOdysseyPainterEditorGuide::ComputeTurnDegrees`;
- FOdysseyPainterEditorGuideEditHUD draws the handles and the outline in the guide's color. The outline is always one pixel thick.

On an animation, an edit writes the geometry of the current frame, adding a key when needed.

# Snapping {#guides-snapping}
A guide snaps strokes in one of two modes (`EOdysseyPainterEditorGuideSnapping`):
- **Absolute**: the stroke follows the guide's own shape, returned by `GetPaths`;
- **Relative**: the stroke follows a shape derived from the guide through the stroke's start, returned by `GetRelativePaths`, for example a parallel to a line or a ray to a vanishing point.

FOdysseyPainterEditorStrokeSnapping applies snapping to the strokes of the drawing tools:
- a stroke starting within the snapping distance of a guide in Absolute mode follows the closest one at once;
- otherwise, once the stroke leaves a dead zone around its first point, it follows the Relative path closest to its direction. The points received meanwhile are held back, then snapped;
- the stroke keeps its path until it ends.

FOdysseyPainterEditorPathSnapper keeps the stroke on the path: each point moves to the closest position on the path, and the stroke runs along the path between consecutive points, so it follows curves however fast the user draws.  
Snapping paths are clipped to the texture, while the display runs to the viewport edges. The distances come from the painter editor settings, in screen pixels.

# Viewport overlays {#guides-overlays}
Overlays are fixed charts drawn over the texture. They are not guides: they are not stored in the asset, not edited, and strokes do not snap to them.  
They are chosen in the viewport settings menu (the gear button), in the **Overlay** submenu:

| Overlay | Drawing |
| --- | --- |
| Field Chart | A cross through the texture center, graduated every 1/24 of the smaller side, with ticks alternately long and short |
| Safe Area | Two centered rectangles: action safe at 90% and title safe at 80% of the texture |
| Animator Field | A 12-field grid: each quarter of the texture is split into 12 cells across and 12 down, with a circle at the center and the field numbers at the corners of each field |

Only one overlay shows at a time. The overlay, its color and its opacity are per-user settings of UOdysseyPainterEditorSettings (`ViewportOverlay`, `ViewportOverlayColor`, `ViewportOverlayOpacity`), shared by all assets.  
FOdysseyPainterEditorViewportOverlayGeometry computes the segments and the field numbers in texture pixels. FOdysseyPainterEditorViewportOverlay draws them one pixel thick, whatever the zoom, and places each field number inside its grid cell, facing the center.

# Tests {#guides-tests}
The automation tests are in `Source/Iliad/OdysseyGuides/Private/Tests/Core`, under the `Odyssey.Guides` prefix:
- `OdysseyGuidesCore_Tree_Tests.cpp`: grouping into folders, display order, copies, visibility and locking;
- `OdysseyGuidesCore_Key_Tests.cpp`: key interpolation, adding, removing and moving keys;
- `OdysseyGuidesCore_Path_Tests.cpp`: paths, segments and clipping;
- `OdysseyGuidesCore_Shape_Tests.cpp`: the geometry of each guide type;
- `OdysseyGuidesCore_ViewportOverlay_Tests.cpp`: the overlay geometry.

Shared fixtures are in `OdysseyGuidesTestUtils.h`. Run them from the Session Frontend, or with `Automation RunTests Odyssey.Guides`.

# Adding a guide type {#guides-new-type}
1. Add a value to `EOdysseyPainterEditorGuideType`.
2. In OdysseyGuides, create a guide class in `Public/Shapes` with its state struct and key struct, and override the virtual functions of UOdysseyPainterEditorGuide: type, keys, state access, `GetPaths`, `GetRelativePaths`, `SupportsSnapping` and `InitializeForTexture`.
3. In OdysseyPainterEditor, create a visualizer in `Private/Guides` and return it from `FOdysseyPainterEditorGuideVisualizer::Find`.
4. In SOdysseyPainterEditorGuidesPanel, add the type to the creation menu and give it an icon in `GetTypeBrush`.
5. Add Core tests of its geometry in `Private/Tests/Core`.
