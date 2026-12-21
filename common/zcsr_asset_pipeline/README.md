# zcsr_asset_pipeline

Game-agnostic offline asset pipeline. This is a tool-layer module, not a
runtime renderer and not a game asset table.

## Modules

- `reanim.py`: parse compiled reanim definitions, evaluate integer frames,
  render a PNG sheet + GIF preview. It receives an explicit source root; it
  does not read a game-specific environment variable or cache path.
- `compose.py`: compose multiple track sets from a recipe. It supports layer
  filtering, offsets, alpha, frame modes, attachments and a source root passed
  by the caller.
- `strip.py`: turn `assets_src/<id>/source.gif + meta.txt` into one RGBA strip
  and manifest rows. The consumer supplies manifest path, header and prefixes.
- `atlas.py`: pack ANIM strips into atlas pages and write an atlas manifest.
  The consumer supplies manifest paths and header.
- `mesh_convert.py`: offline converter for external 3D models (OBJ / glTF /
  GLB) into the engine minimal mesh format `*.zcmesh` (32-byte
  `zcsr_gl_3d_vertex` records: position, normal, UV) plus a small pure-stdlib
  software-rasterized preview PNG. It only carries geometry + normal + UV;
  materials, textures, skins, animations and Draco-compressed meshes are
  rejected or ignored. The engine itself never imports OBJ/glTF/GLB; it
  consumes the baked `.zcmesh` payload. The pipeline uses the Python standard
  library only, with no third-party dependencies; it was developed and tested
  on Python 3.13.

## Usage

Convert a mesh with the package on `PYTHONPATH` (run from the repository
checkout):

```sh
PYTHONPATH=common python3 -m zcsr_asset_pipeline.mesh_convert model.obj \
  -o build/model.zcmesh --preview build/model.png --size 256
```

The input is an OBJ, glTF or GLB file; `-o` selects the output `.zcmesh` path.
`--preview` writes a best-effort preview PNG and `--size` sets its square canvas
(default 256); the preview does not affect the baked `.zcmesh`.

## Boundary

- No game instance names or genre-specific nouns in this directory.
- Recipes, asset IDs, palette values and source-root policies belong to the
  consuming game repository.
- Runtime never imports this package. It consumes baked PNG strips, atlas pages
  and manifests.
