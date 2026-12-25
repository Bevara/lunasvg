# lunasvg
This filter draws SVG and SVGZ drawings using lunasvg, with substitute fonts.

The picture is on white, or on the background that the style of the root element
asks for, at the size of the drawing; one smaller than 1024 pixels is enlarged so
that its longer side has 1024. SVG compressed with gzip (SVGZ), in UTF-16, and
with entities defined in its DOCTYPE is read too.

What differs from a web browser:
- filters (blur, shadows, lighting, blending of `feBlend`...) are not applied: the
  elements are drawn without them;
- texts are drawn with the module's own fonts (a sans serif, a serif and a
  fixed-width one, for the Latin, Greek and Cyrillic scripts), whatever the
  drawing asks for; `textPath`, vertical text and the `font` shorthand of CSS are
  not read;
- nothing is animated, no script runs, and `foreignObject` is left out;
- pictures and style sheets in other files are not fetched: only pictures in the
  drawing itself (`data:` addresses) are shown.

lunasvg comes with a patch (`lunasvg.patch`, among the sources of the player's
third-party libraries) that bounds what a damaged drawing can ask for.

## Requirements

[CMake](https://cmake.org/) is used as a build system. To install it, follow
[Debian build instructions](developing_in_debian.md).

[Emscripten SDK](https://emscripten.org/) is required for building
WebAssembly artifacts. To install it, follow the
[Download and Install](https://emscripten.org/docs/getting_started/downloads.html)
guide:

```bash
cd $OPT

# Get the emsdk repo.
git clone https://github.com/emscripten-core/emsdk.git

# Enter that directory.
cd emsdk

# Download and install the latest SDK tools.
./emsdk install latest

# Make the "latest" SDK "active" for the current user. (writes ~/.emscripten file)
./emsdk activate latest
```

## Building the accessor

```bash
# Setup EMSDK and other environment variables. In practice EMSDK is set to be
# $OPT/emsdk.
source $OPT/emsdk/emsdk_env.sh

# Assuming you are in the root level of the cloned repo :
emcmake cmake .
emmake make
```

Once built, you can use and distribute lunasvg_1.wasm with your universal tags.

## Documentation

For more details, please visit our documentation at https://bevara.com/documentation/develop/.
