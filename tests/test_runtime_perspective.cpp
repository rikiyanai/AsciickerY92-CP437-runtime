#include "../engine/render/render_internal.h"
#include "../engine/render/render_api.h"
#include <cassert>
int main(){
 Renderer r;
 for (double &v:r.mul) v=0; for(double &v:r.add)v=0;
 for(float &v:r.view_pos)v=0;for(float &v:r.view_dir)v=0;for(float &v:r.view_ofs)v=0;
 r.mul[0]=1; r.mul[3]=1; r.mul[5]=1;
 r.view_pos[1]=-100; r.view_dir[1]=0.01f;
 float near[3]={10.0f/HEIGHT_CELLS,0,0};
 float far[3]={10.0f/HEIGHT_CELLS,80.0f/HEIGHT_CELLS,0};
 int a[3],b[3];
 r.perspective=false;assert(ProjectCoords(&r,near,a));assert(ProjectCoords(&r,far,b));assert(a[0]==b[0]);
 r.perspective=true;assert(ProjectCoords(&r,near,a));assert(ProjectCoords(&r,far,b));assert(a[0]>b[0]);
}
