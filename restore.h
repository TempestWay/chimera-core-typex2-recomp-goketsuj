/* Included in gfx_gl.c. Keep each live resource's initialization data in
 * the machine, so a restored miniBox can populate a fresh OpenGL context.
 * Buffer contents are already mirrored by the upstream renderer. */
typedef struct Packet {
    struct Packet *next;
    size_t bytes;
    u32 data[];
} Packet;
static Packet *assets[3][MAX_IDS];
static u32 high_id;

static void remember(u32 type, const void *p, u32 bytes) {
    if (type > C_DECL_CREATE || (type >= C_BUF_CREATE && type <= C_BUF_DESTROY)) return;
    u32 id = *(const GfxId *)p;
    if (id >= MAX_IDS) return;
    if (id > high_id) high_id = id;
    int kind = type == C_DECL_CREATE ? 2 : type >= C_SHADER_CREATE ? 1 : 0;
    Packet **slot = &assets[kind][id];
    if (type == C_TEX_UPLOAD) {
        if (!*slot) return;
        const TexUpload *u = p;
        slot = &(*slot)->next;
        while (*slot) {
            Packet *q = *slot;
            const TexUpload *v = (const TexUpload *)q->data;
            if (v->level == u->level && u->x <= v->x && u->y <= v->y &&
                u->x+u->w >= v->x+v->w && u->y+u->h >= v->y+v->h) {
                *slot = q->next;
                free(q);
            } else slot = &q->next;
        }
    } else {
        while (*slot) {
            Packet *q = *slot;
            *slot = q->next;
            free(q);
        }
        if (type == C_TEX_DESTROY || type == C_SHADER_DESTROY) return;
    }
    Packet *q = malloc(sizeof *q + bytes);
    if (!q) x2_fatal("No memory to preserve GPU resources");
    q->next = NULL;
    q->bytes = bytes;
    memcpy(q->data,p,bytes);
    *slot = q;
}
void gfx_gl_draw_release(void);
void restore_gpu(void) {
    gfx_gl_draw_release();
    gfx_gl_init(1280,720);
    for (u32 i=0; i<=high_id; i++) {
        Packet *q=assets[0][i];
        if (q) {
            free(texs[i]);
            texs[i]=NULL;
            do_tex_create((const TexCreate *)q->data);
            for (q=q->next;q;q=q->next) do_tex_upload((const TexUpload *)q->data);
        }
        q=assets[1][i];
        if (q) {
            const ShaderCreate *s=(const ShaderCreate *)q->data;
            gfx_gl_shader_create(s->id,s->pixel,(const u32 *)(s+1),s->ntokens);
        }
        q=assets[2][i];
        if (q) {
            const DeclCreate *d=(const DeclCreate *)q->data;
            gfx_gl_decl_create(d->id,(const u8 *)(d+1),d->count);
        }
    }
    for (u32 i=0;i<MAX_IDS;i++) if (bufs[i]) {
        Buf *b=bufs[i];
        glGenBuffers(1,&b->buf);
        glBindBuffer(GL_ARRAY_BUFFER,b->buf);
        glBufferData(GL_ARRAY_BUFFER,b->size,b->shadow,GL_DYNAMIC_DRAW);
    }
    gfx_gl_unbind_textures();
}
