#pragma once

#include "core/Image.h"
#include "core/Sprite.h"

namespace sm::draw {

// All functions clip to the image bounds and write `color` directly (no
// blending), which is what pixel-art tools expect: drawing a semi-transparent
// colour produces exactly that colour, and the eraser writes transparency.

// Square brush of `size` pixels centred on (x, y).
void dab(Image& img, int x, int y, Rgba color, int size);

// Bresenham line of brush dabs from a to b (both ends included).
void line(Image& img, Point a, Point b, Rgba color, int size);

// Rectangle spanning the two corners (inclusive).
void rect(Image& img, Point a, Point b, Rgba color, int size, bool filled);

// Ellipse inscribed in the box spanning the two corners (inclusive).
void ellipse(Image& img, Point a, Point b, Rgba color, bool filled);

// Replaces the region of pixels equal to the one at (x, y). When not
// `contiguous`, every pixel of that colour in the image is replaced.
// Returns the number of pixels changed.
int floodFill(Image& img, int x, int y, Rgba color, bool contiguous);

void flipHorizontal(Image& img);
void flipVertical(Image& img);

// Normalised box spanning two inclusive corners.
Box boxFromCorners(Point a, Point b);

}  // namespace sm::draw
