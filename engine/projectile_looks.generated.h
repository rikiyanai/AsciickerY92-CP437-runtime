// Generated from assets/equipment/projectiles.json. Both ports share this source.
#pragma once
#include <stdint.h>
#include <math.h>
struct ProjectileLookDef { uint16_t item; uint64_t flight_us; float units_per_tick; uint64_t delay_us,after_us; float tail_fraction; uint8_t tail_glyph,head_glyph,tail_color,head_color,dim_head_color,background; bool interpolate_glyphs; };
static const ProjectileLookDef kProjectileLooks[] = {
    {417, 300000, 0.0f, 0, 150000, 0.18f, 61, 45, 231, 226, 220, 16, true},
    {441, 0, 1.25f, 100000, 150000, 0.18f, 43, 15, 141, 231, 177, 255, false},
};
static inline const ProjectileLookDef* ProjectileLookFor(uint16_t id) { for (const auto& p:kProjectileLooks) if(p.item==id)return &p;return nullptr; }
static inline uint64_t ProjectileFlightUs(const ProjectileLookDef* look,const float* from,const float* to) { if(!look)return 0;if(look->units_per_tick<=0)return look->flight_us;float dx=to[0]-from[0],dy=to[1]-from[1];float ticks=ceilf(sqrtf(dx*dx+dy*dy)/look->units_per_tick);if(ticks<2)ticks=2;if(ticks>18)ticks=18;return (uint64_t)ticks*1000000/30; }
