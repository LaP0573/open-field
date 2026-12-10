A bundle's own picture goes in this folder, named by its `picture` in `catalog/bundles.json`.
It is a drawing, an SVG file, and its name has small letters, digits and dashes alone. A picture of pixels (a PNG) does not go here: the check that every commit passes reads drawings and cannot judge pixels ([docs/checking.md](../../docs/checking.md)).
It is drawn like a pack's picture and for the bundle's colour: a box 5 wide to 4 high (`viewBox="0 0 120 96"`), no background, since the page lays it on the bundle's colour as it is.
The colours go by the bundle's place in `catalog/bundles.json`: `#7AA4CC` (blue), `#C9A271` (ochre), `#B9BCAF` (grey), `#FF5B3B` (red), then blue again.
A bundle without a picture shows the picture of the pack its `standin` names.
