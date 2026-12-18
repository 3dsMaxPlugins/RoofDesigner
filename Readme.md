# Roof Designer – User Guide

**Roof Designer** is a 3ds Max 2027 modifier that covers a roof model with roof tiles and puts ridge tiles along its ridges and hips. You model one tile and one ridge tile, apply the modifier to the roof, and tell it which polygons get tiles and which way they run. The modifier fills each polygon edge to edge and cuts the tiles cleanly at the polygon's borders.

Everything stays live. When you change the roof, the tile or a setting, the result updates immediately.

![A gable roof covered with Roof Designer: tiles cut at the polygon edges and ridge tiles along the ridge. The picked roof tile (pink) and ridge tile (red) are at the bottom right.](sample_images/roof_example.png)

---

## Contents

1. [Installation](#1-installation)
2. [Quick start](#2-quick-start)
3. [Preparing your models](#3-preparing-your-models)
4. [The rollout](#4-the-rollout)
5. [Roof tiles on polygons](#5-roof-tiles-on-polygons)
6. [Ridge tiles on edges](#6-ridge-tiles-on-edges)
7. [Sub-object levels and selection](#7-sub-object-levels-and-selection)
8. [Undo, saving and MAXScript](#8-undo-saving-and-maxscript)
9. [Tips and limitations](#9-tips-and-limitations)
10. [Troubleshooting](#10-troubleshooting)

---

## 1. Installation

Roof Designer is installed as a per-user plugin bundle. No administrator rights are needed.

```
%APPDATA%\Autodesk\ApplicationPlugins\RoofDesigner.bundle\
    PackageContents.xml
    Contents\RoofDesigner.dlm
    Contents\en-US\RoofDesigner.dlm.mui
```

3ds Max 2027 loads the bundle automatically when it starts. To check that it loaded, select any geometry object, open the **Modify** panel, and look for **Roof Designer** in the **Modifier List**.

To update the plugin, close 3ds Max first. Max locks the plugin file while it is running. Then replace the files and start Max again.

To uninstall, close 3ds Max and delete the `RoofDesigner.bundle` folder.

---

## 2. Quick start

1. **Model the roof** as a polygon object. Each roof surface can be a quad, a triangle or any other polygon.
2. **Model one roof tile.** It should lie flat, with its length along its local **Y** axis, its width along **X**, and its top facing **+Z**. See [Preparing your models](#3-preparing-your-models).
3. Select the roof and add **Roof Designer** from the Modifier List.
4. Click **Pick object to distribute** and click the tile in a viewport. The label changes to *Distribute: TileName*.
5. Open the modifier's **Polygon** sub-object level and select the roof polygons you want to tile.
6. Click **Y** in the **Polygon Direction** group. Arrows appear on the polygons, pointing up the slope, and the polygons fill with tiles.
7. Optional: open the **Edge** level, select the ridge and hip edges, click **Pick ridge tile**, and pick your ridge tile.
8. Go back to the top level of the modifier to see the finished roof.

---

## 3. Preparing your models

### The roof

* Use an **Editable Poly** or any object that can become a polygon mesh. Other geometry is converted automatically.
* **Any polygon works**: triangles (hip ends, gables), quads, and polygons with more corners, including concave (L-shaped) ones. The tiles are always cut along the polygon's edges.
* Each roof surface can be one large polygon or many small ones. Each polygon is filled on its own.

### The roof tile ("object to distribute")

The modifier reads the tile's size from its bounding box, measured in the tile's own (local) axes:

| Tile axis | Meaning on the roof |
|-----------|---------------------|
| **Y** (length) | Runs along the polygon vector, normally up the slope. Rows of tiles follow each other at this length. |
| **X** (width) | Runs across the polygon. Columns of tiles sit side by side at this width. |
| **Z** (up) | Points away from the roof surface. The **bottom** of the tile sits on the polygon. |

* Tiles are placed at their real size, so they don't overlap each other. To model the usual overlap of real roof tiles, build the overlap into the tile geometry, or make the bounding box slightly shorter than the visible tile.
* The tile's **scale** in the scene is used, so a tile scaled to 50 % appears at 50 % on the roof. Its position and rotation in the scene don't matter.
* The tile can be any geometry object, including one that has modifiers. If you edit the tile, the roof updates.

### The ridge tile

| Ridge axis | Meaning on the roof |
|------------|---------------------|
| **Y** (length) | Runs along the selected edge. |
| **Z** (up) | Points away from the roof, halfway between the two roof surfaces that meet at the edge. |
| **Pivot** | Sits exactly on the edge. |

* Put the ridge tile's **pivot** where it should touch the ridge line, usually at the bottom centre of the tile.
* If the ridge tile was modelled in a different orientation, fix it with the **Rotate X / Y / Z** spinners instead of re-modelling it. See [Ridge tiles on edges](#6-ridge-tiles-on-edges).

---

## 4. The rollout

| Control | What it does |
|---------|--------------|
| **Distribute: *name*** | Shows the picked roof tile, or *&lt;None&gt;*. |
| **Pick object to distribute** | Click it, then click the roof tile in a viewport. Right-click to cancel. |
| **Ridge: *name*** | Shows the picked ridge tile, or *&lt;None&gt;*. |
| **Pick ridge tile** | Click it, then click the ridge tile in a viewport. |
| **Rotate X / Y / Z** | Rotate the ridge tile around its own pivot before it is placed. Animatable. |
| **Offset** | Lifts the roof tiles off the surface along the polygon normal. Use a negative value to sink them in. Animatable. Does not affect ridge tiles. |
| **Keep roof** | **On**: the roof mesh stays visible under the tiles. **Off**: only the tiles and ridge tiles are output. While you work at Edge or Polygon level, the roof is always shown so you can select it. |
| **Polygon Direction › X / Y** | Gives the selected polygons a tile direction. See [Roof tiles on polygons](#5-roof-tiles-on-polygons). |
| **Polygon Direction › None** | Clears the direction of the selected polygons. They lose their arrow and their tiles. |
| **Reverse orientation** | Flips the direction of the selected polygons. If it is checked before you press X or Y, new directions are created reversed. |
| **Vector angle** | Rotates the direction of the selected polygons around their normal, from −180° to 180°. |
| Info line | Shows the selected polygons and their direction, for example *4 polygons: +Y (up)*, or tells you what to do next. |

You can't pick the roof object itself as a tile or ridge tile. The pick mode ignores it, because using it would make the modifier depend on itself.

---

## 5. Roof tiles on polygons

A polygon only gets tiles once it has a **direction**. The direction is shown in the viewport as an arrow, the **polygon vector**. Tiles are laid in rows along this arrow.

### Setting a direction

1. Open the **Polygon** level and select one or more polygons.
2. Click one of:
   * **Y**: the vector runs **up the slope** of each polygon. This is what you want for most roofs. On a completely flat polygon there is no slope, so the object's Y axis is used instead.
   * **X**: the vector follows the roof object's **X axis**, projected onto the polygon.
3. Check **Reverse orientation** to make the vector point the other way, for example down the slope.

The vector starts at one edge, the **start edge**. The modifier picks it from the axis you chose: it is the edge farthest back along that axis, so with **Y** it is the lowest edge, the eave. Where the vector goes from there depends on the polygon's shape:

* **Quads**: from the middle of the start edge to the middle of the opposite edge.
* **Triangles and other polygons**: from the start edge straight into the polygon, at a right angle to the start edge.

The info line shows the result. If the selection contains polygons with different directions, it says *mixed*, and pressing X or Y gives them all the same direction.

### Rotating the vector

On polygons that aren't rectangles, or when you want tiles laid at an angle, select the polygons and change **Vector angle**:

* **0°** is the direction described above.
* Positive and negative values rotate the arrow around the polygon's normal.
* When the selected polygons have different angles, the spinner field is blank. Typing a value sets all of them.
* A whole spinner drag is a single undo step.

### How the polygon is filled

For each polygon with a direction:

* Tiles are laid in **parallel columns** along the polygon vector. Each column is as wide as the tile (its X size).
* Within a column, tiles follow each other at the tile's length (its Y size), starting where the column enters the polygon.
* Columns and rows continue until the whole polygon is covered. Everything that sticks out past any of the polygon's edges is **cut off** at the edge.
* A concave polygon (for example an L shape) is cut piece by piece along its triangulation. Tiles crossing an inner diagonal are split there, but the pieces still meet without gaps.
* The tile's bottom sits on the polygon surface, raised by **Offset**.

### Arrows in the viewport

While the modifier is open in the Modify panel, every polygon with a direction shows its vector arrow:

* **Yellow**: the polygon is selected.
* **Blue**: the polygon is not selected.

Arrows are hidden when the modifier isn't being edited.

### Removing a direction

Select the polygons and click **None**. Their arrows disappear and they no longer get tiles. Their **Vector angle** is kept, so pressing X or Y later restores the same rotation. This can be undone like any other change.

---

## 6. Ridge tiles on edges

1. Pick a ridge tile with **Pick ridge tile**.
2. Open the **Edge** level and select the ridge and hip edges.
3. Each selected edge gets a row of ridge tiles from one end to the other.

How the row is built:

* The modifier uses the fewest tiles that cover the edge without gaps. The first tile is flush with one end and the last with the other, and the spacing is spread evenly, so neighbouring ridge tiles may overlap slightly.
* The tile's Y axis follows the edge, and its Z axis points away from the roof, halfway between the two faces that meet at the edge.
* The tile's pivot sits on the edge.

If the ridge tile points the wrong way, adjust **Rotate X / Y / Z**. The rotation is applied around the tile's pivot before the tile is measured and placed. Typical values are 90° or −90° when a tile was modelled lying along X or standing along Z.

Ridge tiles aren't cut at the ends of an edge.

---

## 7. Sub-object levels and selection

Roof Designer has its own sub-object levels, like the **Poly Select** modifier:

| Level | Used for |
|-------|----------|
| *(top level)* | Viewing the result. |
| **Edge** | Selecting edges for ridge tiles. |
| **Polygon** | Selecting polygons, setting directions and vector angles. |

* All standard selection tools work: click, Ctrl+click to add, Alt+click to remove, region selection, **Select All**, **Select None** and **Select Invert**.
* The selections are stored in the modifier and saved with the scene.
* The selections are passed up the modifier stack, so a modifier above Roof Designer can work on the selected edges or polygons.
* Each object that shares the modifier instance keeps its own selection and directions.

---

## 8. Undo, saving and MAXScript

**Undo.** Selection changes, picking objects, setting X/Y/None, Reverse orientation and Vector angle can all be undone and redone.

**Saving.** Edge and polygon selections, directions, vector angles, the picked objects and all parameters are saved with the `.max` file.

**MAXScript.** The modifier class is `Roof_Designer`. Its parameters can be read, set and animated from script:

| Property | Type | Meaning |
|----------|------|---------|
| `distributionObject` | node | Roof tile |
| `ridgeObject` | node | Ridge tile |
| `ridgeRotateX`, `ridgeRotateY`, `ridgeRotateZ` | angle (degrees) | Ridge tile rotation |
| `offset` | world units | Lift of roof tiles |
| `keepRoof` | boolean | Show the roof mesh |

```maxscript
m = Roof_Designer()
addModifier $Roof m
m.distributionObject = $Tile
m.ridgeObject = $RidgeTile
m.ridgeRotateZ = 90
m.offset = 0.5
```

Selections, directions and vector angles are set interactively and can't be set from MAXScript.

---

## 9. Tips and limitations

* **Scale.** Scaling the roof object doesn't stretch the tiles, because they always keep their true shape and size. After you rescale the roof, the tiles don't refresh on their own. Touch any modifier setting, for example nudge **Offset**, to rebuild them.
* **Performance.** Every tile is real geometry. Small tiles on a large roof can create millions of polygons. Work with a low-poly tile, or with **Keep roof** on and fewer tiled polygons, and swap in the detailed tile at the end. The modifier stops after **200 000 copies** per object.
* **Cut tiles** are left open where they are cut, with no cap faces. This is normally hidden under the neighbouring roof surface or the ridge tiles.
* **Concave polygons** get extra cut faces along the inner diagonals of their triangulation. To avoid them, split the polygon into convex parts in the roof object below the modifier.
* **Changing the roof's topology** (adding or removing polygons or edges below the modifier) can shift which polygons the stored selections and directions belong to. Finish the roof's topology first, then set up the tiles.
* **Rendering a tiled roof without the base mesh**: turn **Keep roof** off.

---

## 10. Troubleshooting

| Problem | Solution |
|---------|----------|
| *Roof Designer* is not in the Modifier List | Make sure the bundle folder exists as described in [Installation](#1-installation), then restart 3ds Max. |
| No tiles appear | Check that (1) a tile has been picked and (2) the polygons have a direction: arrows are visible at Polygon level. |
| Info line: *Selected polygons are degenerate.* | The selected polygons have no area (for example, all their corners lie on one line). Fix the roof model. |
| Info line: *Go to Polygon level to set.* | Directions can only be set at the **Polygon** sub-object level. |
| Tiles run the wrong way | Select the polygons and click the other axis, toggle **Reverse orientation**, or adjust **Vector angle**. |
| Tiles are lying on their side or upside down | The tile was modelled in the wrong orientation. Rotate the tile's geometry (not the object) so that its length is along local Y and its top faces +Z. Use *Affect Pivot Only* or *Reset XForm* in 3ds Max. |
| Tiles are buried in or floating above the roof | Adjust **Offset**. |
| Ridge tiles point the wrong way | Adjust **Rotate X / Y / Z**. |
| Ridge tiles sit too high or too low | Move the ridge tile's **pivot** to the point that should touch the ridge line. |
| The roof disappeared | **Keep roof** is off. The roof is only shown at the Edge and Polygon levels. |
| The pick button doesn't accept an object | You can't pick the roof object itself, and the object must be geometry. |
