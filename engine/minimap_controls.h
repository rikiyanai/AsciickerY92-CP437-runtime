#pragma once
// Cell coordinates, matching the renderer. A captured map drag never steers the player.
enum { MINIMAP_CELLS_W = 32, MINIMAP_CELLS_H = 16 };
struct MinimapBounds {
 int x, y, w, h;
 bool contains(int px,int py) const { return px>=x && py>=y && px<x+w && py<y+h; }
};
inline MinimapBounds RuntimeMinimapBounds(int width,int height,bool expanded) {
 if (expanded) return width>=MINIMAP_CELLS_W+10 && height>=MINIMAP_CELLS_H+8 ? MinimapBounds{width-MINIMAP_CELLS_W-2,0,MINIMAP_CELLS_W+2,MINIMAP_CELLS_H+4} : MinimapBounds{0,0,0,0};
 return width>=10 && height>=4 ? MinimapBounds{width-10,1,8,3} : MinimapBounds{0,0,0,0};
}
// Dismiss in either horizontal direction; a vertical scroll or a tap is not a swipe.
inline bool MinimapHorizontalSwipe(int dx,int dy) {
 const int horizontal = dx < 0 ? -dx : dx;
 const int vertical = dy < 0 ? -dy : dy;
 return horizontal >= 3 && horizontal > vertical;
}
