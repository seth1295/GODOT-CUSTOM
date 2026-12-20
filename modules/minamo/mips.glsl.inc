R"SEA(#version 450
layout(local_size_x=8,local_size_y=8) in;
layout(set=0,binding=0,rgba16f) uniform readonly image2DArray src;
layout(set=0,binding=1,rgba16f) uniform writeonly image2DArray dst;
void main(){
 ivec3 p=ivec3(gl_GlobalInvocationID);
 if(any(greaterThanEqual(p,imageSize(dst))))return;
 ivec3 q=ivec3(p.xy*2,p.z);
 imageStore(dst,p,.25*(imageLoad(src,q)+imageLoad(src,q+ivec3(1,0,0))+imageLoad(src,q+ivec3(0,1,0))+imageLoad(src,q+ivec3(1,1,0))));
}
)SEA"
