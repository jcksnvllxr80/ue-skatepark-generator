# Skatepark Generator

An Unreal Engine plugin that builds skateparks from a seed and a few settings, in the editor and while the game runs. Ramps, bowls, ledges, rails, stairs, graffiti, collision and the edges to grind on all come from code. The same settings always give the same park.

Made and tested with Unreal Engine 5.9. It needs the engine's own Procedural Mesh Component plugin, which it turns on by itself.

## Install

1. Get it into your project's `Plugins` folder:

   ```
   git clone https://github.com/jcksnvllxr80/ue-skatepark-generator.git Plugins/SkateparkGen
   ```

2. Turn on "Skatepark Generator" under Edit > Plugins, and restart the editor. A project with C++ builds it along with the rest.

## A whole park

Drag a **Skatepark** into the level and change its settings. It is built again after each change.

| Setting | What it does |
|---|---|
| Seed | Another number gives another park |
| Style | `Street`: ramps at both ends, and ledges, rails, stairs and boxes between them. `Bowl`: a bowl, a half pipe and round walls. `Mixed`: some of both. `Indoor`: a big half pipe along one wall, a mini ramp, roll-ins from both ends and a box to jump between them |
| Length, Width | Of the floor, in cm. It reaches 60 cm further on each side |
| Difficulty | 0 is low and gentle, 1 is high and steep |
| Graffiti | Share of the walls that are painted on |
| Floor Depth | How far the sides of the floor go down, for ground that isn't quite level |
| Look | Your own materials. Anything left empty is the plugin's |

While the game runs, in Blueprints use **Spawn** (Skatepark), or in C++:

```cpp
FSkateparkSettings Settings;
Settings.Seed = 42;
Settings.Style = ESkateparkStyle::Bowl;
ASkatepark::Spawn(this, FTransform(Location), Settings);
```

The floor is at the height of the actor. After changing a setting of a park that is already there, call `Rebuild`.

## By hand

A **Skatepark Piece** is one ramp, bowl, ledge, rail, box or staircase, with its own length, width, height, radius and angle. **Mini Ramp** is a half pipe made of wood, like people build behind their house. **Roll In** is a high platform with a long slope, to pick up speed.

For a hall, use the `Indoor` style and give **Look > Concrete** the wood material. The floor stays concrete. It suits halls of 30 by 20 m and up.

## Changing a park by hand

Select a **Skatepark** in the level. Its details have buttons under **Skatepark > Editor**:

| Button | What it does |
|---|---|
| Random Park | A new seed, and the park made from it |
| Pull Apart | Every ramp, rail and box becomes a Skatepark Piece fixed to the park. Move, turn, copy (Alt+drag or Ctrl+D) and delete them like any actor. Scaling one changes its length, width and height, so its curves keep their shape. Add new ones from Place Actors: a piece dropped on the floor joins the park |
| Put Together | The pieces become one park again |
| Check Parts | Lists parts that overlap or stick out over the edge of the floor in the Map Check window. Build > Map Check runs it too |
| Save Layout | Saves the park as it is now in `/Game/Skateparks`, or over its **Layout**. Set a park's **Layout** to open a saved one |
| Back To Seed | Forgets the layout and the changes: the park comes from its seed again |

Edit > Undo takes back every one of them. The parts can also be changed as numbers: tick **By Hand** and edit **Parts**. While the game runs, **Spawn Layout** puts a saved park in the world.

## Grinding

Every rail, ledge and lip has `USkateRail` components: a straight edge along their X axis, `Length` cm long, and whether it is metal. `USkateRail::FindNear` gives the nearest one to a point. Add the component to your own meshes to make them grindable too. The plugin has no skateboard.

## Multiplayer

Parks aren't replicated. Spawn the same settings at the same place on every machine.

## Saving

Only the settings, the parts changed by hand and the layout are saved with the level. The shape is made again when it loads.

## Textures and materials

`Scripts/make_textures.py` (Python with numpy and Pillow) draws all textures, and `Scripts/make_materials.py` (inside the editor) makes the materials. Nothing in here comes from anybody else.

## Tests

`SkateparkGen.*` in the automation tests.

## Licence

MIT, see [LICENSE](LICENSE).
