/* os30 geometry acceleration. Included after the RSP declarations.
 * A conservative AABB test keeps depth and w inside their clip bounds and
 * x/y inside a bounded guard band that fits the GPU's screen coordinates.
 * Matrix snapshots preserve partial reloads and later matrix changes. */
#ifndef GFX_GPU_GEOMETRY_REFERENCE
#define GFX_GPU_GEOMETRY_REFERENCE 0
#endif
struct GeometryContext {
    int32_t matrix[12];  /* x/y/w: Q8.24 coefficients, Q24.8 translations */
    float z[4], fog_w[4];
    uint32_t owners, serial;
    float cull_origin[3], cull_det;
};
struct GeometryVertex { int16_t pos[3]; uint8_t context, fog; int16_t fog_mul, fog_offset; };
static struct GeometryContext geometry_contexts[32];
static struct GeometryVertex geometry_vertices[32];
/* Nonzero only for a complete immutable source range. Store an integer
 * adjusted address, avoiding pointer arithmetic before the source object. */
static uintptr_t geometry_batch_source;
static uint32_t geometry_batch_mask;
static unsigned geometry_batch_context;
static uint32_t geometry_valid, geometry_pending;
static uint32_t geometry_depth[32];
static unsigned geometry_context_next;
static uint32_t geometry_serial, geometry_mvp_epoch=1, geometry_cached_epoch;
static int geometry_cached_context=-1;
static float geometry_cached_aspect;
unsigned sm64_geometry_batches, sm64_geometry_vertices, sm64_geometry_fallbacks;
unsigned sm64_geometry_triangles;

/* The SDK linker places executable code and const assets together in .text,
 * followed by __EH_FRAME_BEGIN__. Only this immutable range is cached; Vtx
 * arrays in .data, heap and frame buffers are rescanned after every G_VTX. */
#ifndef OF_PC
extern void _start(void);
extern const unsigned char __EH_FRAME_BEGIN__[];
#endif
struct GeometryInputV {int16_t ob[3];uint16_t flag;int16_t tc[2];uint8_t cn[4];};
struct GeometryInputN {int16_t ob[3];uint16_t flag;int16_t tc[2];int8_t n[3];uint8_t a;};
typedef union {struct GeometryInputV v;struct GeometryInputN n;} GeometryInput;
struct GeometryBounds {const Vtx *source;unsigned count,offset,valid;float box[6];};
static struct GeometryBounds geometry_bounds_cache[1024];
static GeometryInput geometry_input_pool[16384],geometry_input_temporary[32];
static unsigned geometry_input_used;
static const GeometryInput *geometry_inputs;
static bool geometry_inputs_valid;
struct GeometryPlane { float c[4]; unsigned corner[3]; };
static struct GeometryPlane geometry_planes[8],geometry_frustum_planes[6];
static uint32_t geometry_planes_epoch;
static float geometry_planes_aspect;

/* Const model inputs are normalized once into the hardware's 16-bit vertex
 * layout. Mutable inputs are rebuilt; fractional positions use the CPU.
 * Before another G_VTX can recycle the pool, surviving pending attributes
 * are materialized and overwritten slots are discarded. Live geometry
 * slots own their positions and matrix snapshots independently. */
static const float *geometry_bounds(const Vtx *vertices,unsigned count,float box[6]) {
    struct GeometryBounds *cached=NULL;
    GeometryInput *input=geometry_input_temporary;
#ifndef OF_PC
    uintptr_t address=(uintptr_t)vertices,end=(uintptr_t)__EH_FRAME_BEGIN__;
    if(address>=(uintptr_t)&_start && address<end && count<=(end-address)/sizeof(Vtx)) {
        unsigned hash=(((uint32_t)(address>>3)^(count*40503u))*2654435761u)>>22;
        unsigned tries=0,index=hash;
        for(;tries<1024;tries++,index=(index+1)&1023u) {
            cached=&geometry_bounds_cache[index];
            if(!cached->source)break;
            if(cached->source==vertices && cached->count==count) {
                geometry_inputs=&geometry_input_pool[cached->offset];
                geometry_inputs_valid=cached->valid;return cached->box;
            }
        }
        if(tries==1024 || geometry_input_used+count>16384) {
            memset(geometry_bounds_cache,0,sizeof(geometry_bounds_cache));geometry_input_used=0;
            cached=&geometry_bounds_cache[hash];
        }
        cached->offset=geometry_input_used;geometry_input_used+=count;
        input=&geometry_input_pool[cached->offset];box=cached->box;
    }
#endif
    float lo[3]={vertices[0].v.ob[0],vertices[0].v.ob[1],vertices[0].v.ob[2]};
    float hi[3]={lo[0],lo[1],lo[2]};
    bool valid=true;
    for(unsigned i=0;i<count;i++) {
        for(unsigned k=0;k<3;k++) {
            float value=vertices[i].v.ob[k];
            if(value<lo[k])lo[k]=value;
            if(value>hi[k])hi[k]=value;
            if(!(value>=-32768.0f && value<=32767.0f)) {valid=false;input[i].v.ob[k]=0;}
            else {
                int16_t integral=(int16_t)value;input[i].v.ob[k]=integral;
                if((float)integral!=value)valid=false;
            }
        }
        input[i].v.tc[0]=vertices[i].v.tc[0];input[i].v.tc[1]=vertices[i].v.tc[1];
        memcpy(input[i].v.cn,vertices[i].v.cn,4);
    }
    for(unsigned k=0;k<3;k++) {box[2*k]=lo[k];box[2*k+1]=hi[k];}
    if(cached) {cached->source=vertices;cached->count=count;cached->valid=valid;}
    geometry_inputs=input;geometry_inputs_valid=valid;
    return box;
}

static void geometry_update_planes(float aspect) {
    if(geometry_planes_epoch==geometry_mvp_epoch && geometry_planes_aspect==aspect)return;
    for(int p=0;p<8;p++) {
        struct GeometryPlane *plane=&geometry_planes[p];
        for(int k=0;k<4;k++) {
            float w=rsp.MP_matrix[k][3];
            float c;
            if(p==0)c=w;
            else if(p==1)c=-w;
            else {
                int axis=(p-2)/2;
                float v=rsp.MP_matrix[k][axis]*(axis==0?aspect:1.0f);
                struct GeometryPlane *view=&geometry_frustum_planes[p-2];
                float vc=w+((p&1)?v:-v);
                view->c[k]=vc;
                if(k<3)view->corner[k]=2*k+(vc<0.0f);
                c=w*(axis<2?4.0f:1.0f)+((p&1)?v:-v);
            }
            plane->c[k]=c;
            if(k<3)plane->corner[k]=2*k+(c<0.0f);
        }
        plane->c[3]+=p==0?-4.0f:p==1?32760.0f:-2.0f;
    }
    geometry_planes_epoch=geometry_mvp_epoch;geometry_planes_aspect=aspect;
}

static unsigned geometry_outside(const float *box) {
    static const unsigned clip[6]={CLIP_RIGHT,CLIP_LEFT,CLIP_TOP,CLIP_BOTTOM,CLIP_NEAR,CLIP_FAR};
    for(unsigned i=0;i<6;i++) {
        const struct GeometryPlane *p=&geometry_frustum_planes[i];
        float maximum=box[p->corner[0]^1]*p->c[0]+box[p->corner[1]^1]*p->c[1]
                     +box[p->corner[2]^1]*p->c[2]+p->c[3];
        if(maximum < -2.0f)return clip[i];
    }
    return 0;
}

static __attribute__((noinline)) int geometry_prepare(const Vtx *vertices, size_t count, size_t first,
                            float aspect) {
    SM64_PERF_SCOPE(SM64_PERF_VTX_PREP);
    geometry_batch_mask=0;
    if (!gfx_gpu_geometry_enabled() || first >= 32)
        return 0;
    uint32_t mask=count>=32-first ? (0xffffffffu<<first) : (((1u<<count)-1u)<<first);
    uint32_t release=geometry_valid&mask;
    geometry_valid&=~mask; geometry_pending&=~mask;
    /* A context often owns the entire reloaded range. Release all of its
     * affected slots together instead of updating three masks per vertex. */
    for(unsigned i=first;release;i++) if(release&(1u<<i)) {
        struct GeometryContext *context=&geometry_contexts[geometry_vertices[i].context];
        release&=~context->owners;
        context->owners&=~mask;
    }
    // Intro/file-select use stub level 1 and perspective menu meshes. Keep
    // their existing constant-depth sampling; this trial targets gameplay.
    if (gCurrLevelNum <= LEVEL_UNKNOWN_3
        || count > 32-first || count < 8 || !(rsp.geometry_mode & G_ZBUFFER)
        || (rsp.geometry_mode & G_TEXTURE_GEN)
        || (rsp.MP_matrix[0][3]==0 && rsp.MP_matrix[1][3]==0
            && rsp.MP_matrix[2][3]==0)) return 0;
    float temporary[6];
    const float *box=geometry_bounds(vertices,count,temporary);
    if(!geometry_inputs_valid)return 0;
    // Keep constant-depth faces on their existing whole-triangle sampler.
    if(!((box[0]!=box[1] && rsp.MP_matrix[0][3]!=0)
       ||(box[2]!=box[3] && rsp.MP_matrix[1][3]!=0)
       ||(box[4]!=box[5] && rsp.MP_matrix[2][3]!=0)))return 0;
    geometry_update_planes(aspect);
    unsigned outside=geometry_outside(box);
    if(outside) {vertex_cull_capture(vertices,count,first,aspect,outside);return 2;}

    for(int p=0;p<8;p++) {
        const struct GeometryPlane *plane=&geometry_planes[p];
        float minimum=box[plane->corner[0]]*plane->c[0]
                     +box[plane->corner[1]]*plane->c[1]
                     +box[plane->corner[2]]*plane->c[2]+plane->c[3];
        if(!(minimum>0.0f))return 0;
    }

    unsigned context;
    struct GeometryContext *g;
    if(geometry_cached_context>=0 && geometry_cached_epoch==geometry_mvp_epoch
       && geometry_cached_aspect==aspect) {
        context=geometry_cached_context;g=&geometry_contexts[context];
    } else {
    SM64_PERF_SCOPE(SM64_PERF_VTX_MATRIX);
    context=geometry_context_next;
    for(unsigned i=0;i<32 && geometry_contexts[context].owners;i++)
        context=(context+1)&31;
    g=&geometry_contexts[context];
    if(g->owners) return 0;
    const int columns[3]={0,1,3};
    for(int row=0;row<3;row++) {
        float scale=row==0?aspect:1.0f;
        for(int k=0;k<4;k++) {
            float v=rsp.MP_matrix[k][columns[row]]*scale;
            if (!(fabsf(v)<(k==3?8000000.0f:127.0f))) return 0;
            g->matrix[row*4+k]=(int32_t)lrintf(v*(k==3?256.0f:16777216.0f));
        }
    }
    for(int k=0;k<4;k++) {g->z[k]=rsp.MP_matrix[k][2];g->fog_w[k]=rsp.MP_matrix[k][3];}
    float a[3][4];
    for(int row=0;row<3;row++) for(int k=0;k<4;k++)
        a[row][k]=g->matrix[row*4+k]*(k==3?1.0f/256.0f:1.0f/16777216.0f);
    float adj[3][3];
    for(int i=0;i<3;i++) for(int j=0;j<3;j++) {
        int r1=(j+1)%3,r2=(j+2)%3,c1=(i+1)%3,c2=(i+2)%3;
        adj[i][j]=a[r1][c1]*a[r2][c2]-a[r1][c2]*a[r2][c1];
    }
    g->cull_det=a[0][0]*adj[0][0]+a[0][1]*adj[1][0]+a[0][2]*adj[2][0];
    for(int i=0;i<3;i++)
        g->cull_origin[i]=adj[i][0]*a[0][3]+adj[i][1]*a[1][3]+adj[i][2]*a[2][3];
    g->serial=++geometry_serial;

    geometry_cached_context=context;geometry_cached_epoch=geometry_mvp_epoch;
    geometry_cached_aspect=aspect;
    }

    g->owners|=mask;geometry_valid|=mask;geometry_pending|=mask;
    geometry_context_next=(context+1)&31;
    const uint8_t fog=configEnableFog && (rsp.geometry_mode&G_FOG);
    const int16_t fog_mul=rsp.fog_mul,fog_offset=rsp.fog_offset;
    geometry_batch_mask=mask;geometry_batch_context=context;
    uintptr_t source_base=0;
#ifndef OF_PC
    uintptr_t source=(uintptr_t)vertices,end=(uintptr_t)__EH_FRAME_BEGIN__;
    if(source>=(uintptr_t)&_start && source<end && count<=(end-source)/sizeof(Vtx))
        source_base=source-first*sizeof(Vtx);
#endif
    geometry_batch_source=source_base;
    for(size_t i=0;i<count;i++) {
        struct GeometryVertex *v=&geometry_vertices[first+i];
        for(int k=0;k<3;k++)v->pos[k]=geometry_inputs[i].v.ob[k];
        v->context=context;
        v->fog=fog;v->fog_mul=fog_mul;v->fog_offset=fog_offset;
    }
    sm64_geometry_batches++;sm64_geometry_vertices+=count;
    return 1;
}

static void geometry_materialize(unsigned slot) {
    if(slot>=32)return;
    uint32_t bit=1u<<slot;
    if(!(geometry_pending&bit))return;
    SM64_PERF_COUNT(SM64_PERF_RECOVER,1);
    gfx_materialize_vertex_attributes(slot);
    const struct GeometryVertex *v=&geometry_vertices[slot];
    const struct GeometryContext *g=&geometry_contexts[v->context];
    struct LoadedVertex *d=&rsp.loaded_vertices[slot];
    int32_t q[3];
    for(int row=0;row<3;row++) {
        int64_t sum=0;
        for(int k=0;k<3;k++)sum+=(int64_t)g->matrix[row*4+k]*v->pos[k];
        q[row]=(int32_t)((sum>>16)+g->matrix[row*4+3]);
    }
    d->x=q[0]*(1.0f/256.0f);d->y=q[1]*(1.0f/256.0f);d->w=q[2]*(1.0f/256.0f);
    d->z=v->pos[0]*g->z[0]+v->pos[1]*g->z[1]+v->pos[2]*g->z[2]+g->z[3];
    d->w_inv=RSPV_RCP(d->w);
    geometry_depth[slot]=(uint32_t)((UINT64_C(1)<<38)/(uint32_t)q[2]);
    if(v->fog) {
        float w=v->pos[0]*g->fog_w[0]+v->pos[1]*g->fog_w[1]+v->pos[2]*g->fog_w[2]+g->fog_w[3];
        float wi=w==0.0f?1.0f/0.001f:1.0f/w;
        if(wi<0.0f)wi=32767.0f;
        int fog_i=(int)(d->z*wi*v->fog_mul+v->fog_offset);
        d->color.a=fog_i<0?0:fog_i>255?255:fog_i;
    }
    d->clip_rej=0; /* Depth is inside; x/y clipping is handled by the GPU scissor. */
    geometry_pending &= ~bit;
    sm64_geometry_fallbacks++;
}

static inline __attribute__((always_inline)) int geometry_reject(unsigned i0,unsigned i1,unsigned i2) {
    unsigned cull=rsp.geometry_mode&G_CULL_BOTH;
    if(!cull)return 0;
    if(cull==G_CULL_BOTH)return 1;
    const struct GeometryVertex *v0=&geometry_vertices[i0];
    const struct GeometryVertex *v1=&geometry_vertices[i1];
    const struct GeometryVertex *v2=&geometry_vertices[i2];
    if(v0->context!=v1->context || v0->context!=v2->context)return 0;
    const struct GeometryContext *g=&geometry_contexts[v0->context];
    float u[3],v[3],q[3];
    for(int k=0;k<3;k++) {
        u[k]=(int)v0->pos[k]-(int)v1->pos[k];
        v[k]=(int)v2->pos[k]-(int)v1->pos[k];
        q[k]=g->cull_det*v1->pos[k]+g->cull_origin[k];
    }
    float x=(u[1]*v[2]-u[2]*v[1])*q[0];
    float y=(u[2]*v[0]-u[0]*v[2])*q[1];
    float z=(u[0]*v[1]-u[1]*v[0])*q[2];
    float cross=x+y+z;
    float margin=(fabsf(x)+fabsf(y)+fabsf(z))*0.0001f+1.0f;
    return cull==G_CULL_BACK ? cross>margin : cross<-margin;
}
