// Decode the actual compiled payload through the production runtime helper.
#include "../engine/actor_visual_cells.h"
#include "../engine/actor_visual_profile_table.generated.h"
#include <stdio.h>
#include <vector>
#include <assert.h>
#include <fstream>
#include <map>
#include <string>
#include <iterator>
struct Cell { unsigned char fg,bk,gl,spare; };
int main(int argc,char** argv) {
    std::map<std::string,std::string> files;
    if(argc==3) {
        std::ifstream input(argv[1]);std::string id,name;
        while(input>>id>>name)files[id]=std::string(argv[2])+"/"+name;
    }
    CompiledActorVisualCell values[]={{65,1,2,3}};
    uint32_t offset[]={0};
    CompiledActorVisualCellPayload p={};p.width=1;p.height=1;p.frames=1;p.cells=values;
    p.frame_run_offsets=offset;p.runs="AAA=";p.cell_value_count=1;p.run_count=2;
    Cell out;
    assert(!DecodeActorVisualFrame(p,0,&out,1));
    p.runs="AgA=";assert(!DecodeActorVisualFrame(p,0,&out,1));
    p.runs="AQE=";assert(!DecodeActorVisualFrame(p,0,&out,1));
    p.runs="AQA=";assert(DecodeActorVisualFrame(p,0,&out,1));
    assert(out.gl==65 && out.fg==1 && out.bk==2 && out.spare==3);
    assert(!DecodeActorVisualFrame(p,1,&out,1));
    for(const auto& row:kCompiledActorVisualCellPayloads) {
        std::vector<Cell> frame((size_t)row.width*row.height);
        uint64_t hash=14695981039346656037ull;
        std::vector<unsigned char> expected;
        if(argc==3) {
            auto file=files.find(row.profile_id);if(file==files.end())return 3;
            std::ifstream input(file->second,std::ios::binary);
            expected.assign(std::istreambuf_iterator<char>(input),{});
            if(expected.size()!=frame.size()*row.frames*4) {
                fprintf(stderr,"topology mismatch %s expected %zu actual %zu\n",row.profile_id,expected.size(),frame.size()*row.frames*4);return 4;
            }
        }
        size_t at=0;
        for(unsigned f=0;f<row.frames;f++) {
            if(!DecodeActorVisualFrame(row,f,frame.data(),frame.size())) return 2;
            for(const auto& c:frame) for(unsigned char b:{c.gl,c.fg,c.bk,c.spare}) {
                if(argc==3 && expected[at++]!=b) {
                    fprintf(stderr,"cell mismatch %s byte %zu expected %u actual %u\n",row.profile_id,at-1,expected[at-1],b);return 5;
                }
                hash^=b;hash*=1099511628211ull;
            }
        }
        printf("%s %u %u %u %016llx\n",row.profile_id,row.width,row.height,row.frames,(unsigned long long)hash);
    }
}
