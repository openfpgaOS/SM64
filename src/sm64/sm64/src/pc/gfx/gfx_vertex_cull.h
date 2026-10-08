/* Defer invisible vertex batches. A later mixed triangle can still recover
 * every attribute from the vertex and RSP state as it stood at G_VTX. */
struct CulledVertexContext {
    float matrix[4][4], coefficients[MAX_LIGHTS][3], aspect;
    Light_t lights[MAX_LIGHTS+1];
    uint32_t owners, mode;
    unsigned num_lights;
    uint16_t scale_s,scale_t;
    int16_t fog_mul,fog_offset;
    bool fog;
};
static struct CulledVertexContext culled_contexts[32];
static Vtx culled_vertices[32];
static uint8_t culled_context[32];
static uint32_t culled_pending,culled_cached_epoch;
static int culled_cached_context=-1;
static float culled_cached_aspect;
static bool culled_cached_fog;
unsigned sm64_render_stats[32];

static void vertex_cull_release(size_t first,size_t count) {
    if(first>=32)return;
    uint32_t mask=count>=32-first?(0xffffffffu<<first):(((1u<<count)-1u)<<first);
    uint32_t release=culled_pending&mask;
    culled_pending&=~mask;
    for(unsigned i=first;release;i++)if(release&(1u<<i)) {
        struct CulledVertexContext *c=&culled_contexts[culled_context[i]];
        release&=~c->owners;c->owners&=~mask;
    }
}

static void vertex_cull_capture(const Vtx *vertices,unsigned count,unsigned first,
                                float aspect,unsigned clip) {
    unsigned index;
    struct CulledVertexContext *c;
    if(culled_cached_context>=0 && culled_cached_epoch==vertex_state_epoch
       && culled_cached_aspect==aspect && culled_cached_fog==configEnableFog) {
        index=culled_cached_context;c=&culled_contexts[index];
    } else {
        for(index=0;index<32 && culled_contexts[index].owners;index++);
        c=&culled_contexts[index];
        memcpy(c->matrix,rsp.MP_matrix,sizeof(c->matrix));
        c->num_lights=rsp.current_num_lights;
        memcpy(c->lights,rsp.current_lights,c->num_lights*sizeof(c->lights[0]));
        memcpy(c->coefficients,rsp.current_lights_coeffs,sizeof(c->coefficients));
        c->aspect=aspect;c->mode=rsp.geometry_mode;
        c->scale_s=rsp.texture_scaling_factor.s;c->scale_t=rsp.texture_scaling_factor.t;
        c->fog_mul=rsp.fog_mul;c->fog_offset=rsp.fog_offset;
        c->fog=configEnableFog && (rsp.geometry_mode&G_FOG);
        culled_cached_context=index;culled_cached_epoch=vertex_state_epoch;
        culled_cached_aspect=aspect;culled_cached_fog=configEnableFog;
    }
    uint32_t mask=count==32?0xffffffffu:((1u<<count)-1u)<<first;
    culled_pending|=mask;c->owners|=mask;
    for(unsigned i=0;i<count;i++) {
        culled_vertices[first+i]=vertices[i];culled_context[first+i]=index;
        rsp.loaded_vertices[first+i].clip_rej=clip;
    }
    sm64_render_stats[0]++;sm64_render_stats[1]+=count;
}

static void vertex_cull_materialize(unsigned slot) {
    uint32_t bit=1u<<slot;
    if(!(culled_pending&bit))return;
    SM64_PERF_COUNT(SM64_PERF_RECOVER,1);
    const struct CulledVertexContext *c=&culled_contexts[culled_context[slot]];
    const Vtx_t *v=&culled_vertices[slot].v;
    const Vtx_tn *vn=&culled_vertices[slot].n;
    struct LoadedVertex *d=&rsp.loaded_vertices[slot];
    const float (*m)[4]=c->matrix;
    float ox=v->ob[0],oy=v->ob[1],oz=v->ob[2];
    float x=(ox*m[0][0]+oy*m[1][0]+oz*m[2][0]+m[3][0])*c->aspect;
    float y=ox*m[0][1]+oy*m[1][1]+oz*m[2][1]+m[3][1];
    float z=ox*m[0][2]+oy*m[1][2]+oz*m[2][2]+m[3][2];
    float w=ox*m[0][3]+oy*m[1][3]+oz*m[2][3]+m[3][3];
    short u=v->tc[0]*c->scale_s>>16,t=v->tc[1]*c->scale_t>>16;
    if(c->mode&G_LIGHTING) {
        int r=c->lights[c->num_lights-1].col[0];
        int g=c->lights[c->num_lights-1].col[1];
        int b=c->lights[c->num_lights-1].col[2];
        for(unsigned i=0;i+1<c->num_lights;i++) {
            float intensity=vn->n[0]*c->coefficients[i][0]
                           +vn->n[1]*c->coefficients[i][1]+vn->n[2]*c->coefficients[i][2];
            intensity/=127.0f;
            if(intensity>0.0f) {
                r+=intensity*c->lights[i].col[0];
                g+=intensity*c->lights[i].col[1];
                b+=intensity*c->lights[i].col[2];
            }
        }
        d->color.r=r<0?0:r>255?255:r;d->color.g=g<0?0:g>255?255:g;d->color.b=b<0?0:b>255?255:b;
    } else {d->color.r=v->cn[0];d->color.g=v->cn[1];d->color.b=v->cn[2];}
    d->x=x;d->y=y;d->z=z;d->w=w;d->w_inv=RSPV_RCP(w);
    d->u=RSPV_FROM_INT(u);d->v=RSPV_FROM_INT(t);
    d->clip_rej=(x<-w?CLIP_LEFT:0)|(x>w?CLIP_RIGHT:0)|(y<-w?CLIP_BOTTOM:0)
               |(y>w?CLIP_TOP:0)|(z<-w?CLIP_FAR:0)|(z>w?CLIP_NEAR:0);
    if(c->fog) {
        float wi=w==0.0f?1.0f/0.001f:d->w_inv;if(wi<0)wi=32767.0f;
        int fog_i=(int)(z*wi*c->fog_mul+c->fog_offset);
        d->color.a=fog_i<0?0:fog_i>255?255:fog_i;
    } else d->color.a=v->cn[3];
    culled_pending&=~bit;culled_contexts[culled_context[slot]].owners&=~bit;
    sm64_render_stats[2]++;
}
