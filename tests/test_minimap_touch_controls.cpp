#include "../engine/minimap_controls.h"
#include <cassert>
int main(){
 auto full=RuntimeMinimapBounds(80,45,true); assert(full.contains(50,10)); assert(!full.contains(45,10));
 assert(!RuntimeMinimapBounds(40,20,true).contains(35,10));
 auto tab=RuntimeMinimapBounds(80,45,false); assert(tab.contains(72,2)); assert(!tab.contains(69,2));
 assert(MinimapSwipeLeft(-4,1)); assert(!MinimapSwipeLeft(4,0)); assert(!MinimapSwipeLeft(-2,0)); assert(!MinimapSwipeLeft(-4,5));
}
