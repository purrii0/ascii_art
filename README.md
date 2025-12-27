# ASCII Art

A CLI tool that converts images into **colorized ASCII art** rendered directly in the terminal.

## Example
<p align="center">
  <img src="./examples/cat.jpeg" width="43%" />
  <img src="./examples/ascii.jpeg" width="49%" />
</p>


## Features

* Scales images to fit terminal dimensions
* Optional edge detection
* Adjustable character aspect ratio
* Truecolor or retro 3-bit color output
* Lightweight and fast (single C file + stb)


## Building

```bash
gcc main.c -o ascii-view -lm
```

> **Note:** `-lm` is required on Linux because the math library is separate.

## Usage

```bash
./ascii-view <path/to/image> [OPTIONS]
```

## Options

| Option            | Description                            | Default                 |
| ----------------- | -------------------------------------- | ----------------------- |
| `-mw <width>`     | Maximum output width (in characters)   | Terminal width or `64`  |
| `-mh <height>`    | Maximum output height (in characters)  | Terminal height or `48` |
| `-et <threshold>` | Edge detection threshold (`0.0 – 4.0`) | `4.0` (disabled)        |
| `-cr <ratio>`     | Character height-to-width ratio        | `2.0`                   |
| `--retro-colors`  | Use 3-bit (8-color) terminal output    | Off                     |

---

## Notes

* If terminal size cannot be detected, fallback dimensions are used.
* Edge detection is disabled when the threshold is set to the maximum value.


## References

* Original implementation inspiration:
  [https://github.com/gouwsxander/ascii-view](https://github.com/gouwsxander/ascii-view)
* Image loading library (stb):
  [https://github.com/nothings/stb](https://github.com/nothings/stb)

