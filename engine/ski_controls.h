#pragma once
// The button that puts skis on and takes them off, for those who have no J key. Cell coordinates
// with row 0 at the bottom, as large as in the Rust game (src/ui/ski.rs) and at the same place.
struct SkiButtonBounds {
	int x, y, w, h;
	bool contains(int px, int py) const { return px >= x && py >= y && px < x + w && py < y + h; }
};

// Nowhere if the view is too small for it.
inline SkiButtonBounds SkiButton(int width, int height)
{
	return width >= 24 && height >= 30 ? SkiButtonBounds{ 1, 15, 11, 5 } : SkiButtonBounds{ 0, 0, 0, 0 };
}

// It says what it does.
inline const char* SkiButtonText(bool on_skis)
{
	return on_skis ? "WALK" : "SKI";
}
