#include "../engine/minimap_controls.h"
#include <cassert>
int main(){
 auto full=RuntimeMinimapBounds(80,45,true); assert(full.contains(50,10)); assert(!full.contains(45,10));
 assert(!RuntimeMinimapBounds(40,20,true).contains(35,10));
 auto tab=RuntimeMinimapBounds(80,45,false); assert(tab.contains(72,2)); assert(!tab.contains(69,2));
 // Both swipe directions dismiss, including a release just beyond the threshold.
 assert(MinimapHorizontalSwipe(-4,1)); assert(MinimapHorizontalSwipe(4,0));
 assert(MinimapHorizontalSwipe(-3,-2)); assert(MinimapHorizontalSwipe(3,2));
 // Short drags, vertical movement and diagonal ties do not steal a scroll/tap.
 assert(!MinimapHorizontalSwipe(-2,0)); assert(!MinimapHorizontalSwipe(2,0));
 assert(!MinimapHorizontalSwipe(0,0)); assert(!MinimapHorizontalSwipe(-4,5));
 assert(!MinimapHorizontalSwipe(4,-5)); assert(!MinimapHorizontalSwipe(4,4));
}
