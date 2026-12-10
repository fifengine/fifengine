# Cursor API: hotspot, scale and multi-resolution variants

## Hotspot coordinates

Cursor hotspots are always expressed in **base-image pixels**. This is true
for `set(image, hx, hy)`, `setHotspot(hx, hy)`, `getHotspot()` and
`getEffectiveHotspot()`, even when a higher-resolution image variant is loaded
internally. The variant factor is applied only when rendering, never to the
values the public getters report.

`getEffectiveHotspot()` returns the explicit hotspot when one is set, or the
legacy fallback `(-image.getXShift(), -image.getYShift())` otherwise.

## Scale

`setScale(scale)` sets a screen-space cursor scale, clamped to `[0.5, 4.0]`.
The scale is independent of camera zoom and GUI/DPI scaling. The final
on-screen size is always:

```
on-screen size = base_size * scale
```

`getScale()` returns the requested scale, not the scale applied to the loaded
image.

## Multi-resolution variants

`set(image_name, hx, hy)` accepts an image resource name instead of an
`ImagePtr`. Variants are resolved from that base name with a suffix inserted
before the file extension:

```
cursor.png      # factor 1 (base)
cursor@2x.png   # factor 2
cursor@3x.png   # factor 3
```

The smallest available variant whose factor is at least the requested scale is
chosen. If the scale exceeds every available variant, the best available one is
used and the remaining `scale / factor` is applied as the render scale. The
render scale is `scale / factor`, so a variant never multiplies the on-screen
size:

```
on-screen size = (base_size * factor) * (scale / factor) = base_size * scale
```

`getImageScaleFactor()` returns the factor of the loaded variant (`1.0` for the
base image). `setScale()` re-probes the remembered name, so changing the scale
can swap the underlying image. A plain `set(ImagePtr, ...)` (or an animation or
native cursor) forgets the remembered name and resets the factor to `1.0`.
