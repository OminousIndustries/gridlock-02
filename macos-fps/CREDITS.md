# Credits and permissions

## Original game

[Bijan Bowen (OminousIndustries)](https://github.com/OminousIndustries/gridlock-02/tree/145bb977d870b7325086eb7461b2d4174f3e7e5c) created GRIDLOCK ’02. This edition is a direct fork. The original source and screenshots remain at the repository root. The screenshots in this directory were captured in the Mac edition.

## Community work adapted here

| Contributor | Upstream contribution | Integration |
|---|---|---|
| donpimponnousacondom-afk | [4](https://github.com/OminousIndustries/gridlock-02/pull/4) · 4bea416 | Civic, S2000, NSX, Preludes and car photography |
| donpimponnousacondom-afk | [5](https://github.com/OminousIndustries/gridlock-02/pull/5) · 3ef1a17 | Facial expressions, building geometry and damage |
| donpimponnousacondom-afk | [7](https://github.com/OminousIndustries/gridlock-02/pull/7) · bcee06b | IFONE, apps, audio, gallery and camera |
| NanoBotAgent | [11](https://github.com/OminousIndustries/gridlock-02/pull/11) · 6f9a4a8 and [13](https://github.com/OminousIndustries/gridlock-02/pull/13) · b95b0cc | Seasons, gear, interiors, challenges and courier job |

The freapsy fork integrates this work with the Apple Silicon platform layer, first-person camera and controls, character rigs, vehicle handling, extra shops and regression tests. Development used AI-assisted coding and local play tests. The upstream authors retain credit for their contributions.

## Assets

- Character meshes and textures were processed from [MakeHuman](https://www.makehumancommunity.org/) and [makehuman_system_assets_cc0](https://github.com/makehumancommunity/makehuman_system_assets_cc0) using `tools/people.py`.
- Models and textures from [Poly Haven](https://polyhaven.com/license) include `service_pistol`, `baseball_bat`, `asphalt_floor`, `granular_concrete`, `red_brick_03` and `brick_wall_001`. See `tools/guns.py` and `tools/surfaces.py`. These inputs and the MakeHuman system assets above are CC0.
- The shipped binary data under `assets` is compressed geometry and texture data. It contains no executable game build. Vehicle names identify the models represented in the game. No affiliation with manufacturers is implied.

## Licensing scope

The original repository has no project-wide license file at the revision above. The maintainer [commented on reuse](https://github.com/OminousIndustries/gridlock-02/issues/10#issuecomment-7990972741). The [licensing discussion](https://github.com/OminousIndustries/gridlock-02/issues/9) remains the place to follow upstream terms. This fork keeps community contributions attributed and does not assign a blanket license to the game.

The independent Apple platform files `src/gfx.h`, `src/gfx_metal.mm`, `src/pad.h` and `src/pad.mm` in this directory are offered under the [MIT license](LICENSES/Apple-platform-MIT.txt). That grant covers only those files. For other material, consult its respective authors and terms before redistribution.
