#pragma once
#include "actor_visual_profile.h"
#include <stddef.h>

static inline unsigned ActorVisualBase64(char c) {
    if(c>='A' && c<='Z')return c-'A';
    if(c>='a' && c<='z')return c-'a'+26;
    if(c>='0' && c<='9')return c-'0'+52;
    return c=='+'?62:63;
}
static inline bool ActorVisualInteger(const CompiledActorVisualCellPayload& p,size_t& at,uint32_t& value) {
    value=0;
    for(unsigned shift=0;shift<=28;shift+=7) {
        if(at>=p.run_count)return false;
        size_t group=at/3*4;unsigned lane=(unsigned)(at%3);++at;
        unsigned a=ActorVisualBase64(p.runs[group+lane]);
        unsigned b=ActorVisualBase64(p.runs[group+lane+1]);
        unsigned byte=lane==0?((a<<2)|(b>>4)):lane==1?(((a&15)<<4)|(b>>2)):(((a&3)<<6)|b);
        if(shift==28 && (byte&0xf0))return false;
        value|=(uint32_t)(byte&127)<<shift;
        if(!(byte&128))return true;
    }
    return false;
}

// Expand one complete native frame. Output uses the engine's AnsiCell fields.
// No quantization or transparency transformation occurs in storage decoding.
template<class Cell>
static inline bool DecodeActorVisualFrame(const CompiledActorVisualCellPayload& p,
                                         unsigned frame, Cell* out, size_t capacity)
{
    const size_t stride=(size_t)p.width*p.height;
    if(!out || !p.cells || !stride || frame>=p.frames || capacity<stride)return false;
    auto put=[&](size_t i,const CompiledActorVisualCell& c) {
        out[i].fg=c.fg;out[i].bk=c.bg;out[i].gl=(uint8_t)c.glyph;out[i].spare=c.spare;
    };
    if(!p.frame_run_offsets) {
        for(size_t i=0;i<stride;i++)put(i,p.cells[(size_t)frame*stride+i]);
        return true;
    }
    if(!p.runs || !p.cell_value_count)return false;
    size_t output=0,index=p.frame_run_offsets[frame];
    while(output<stride) {
        uint32_t count,value;
        if(!ActorVisualInteger(p,index,count) || !ActorVisualInteger(p,index,value) ||
           !count || output+count>stride || value>=p.cell_value_count)return false;
        for(unsigned n=0;n<count;n++)put(output++,p.cells[value]);
    }
    return true;
}
