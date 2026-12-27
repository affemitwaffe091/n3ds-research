/* Only for metadata-only live decoders. No displayed pixel aliases. */
typedef struct {
    AVFrame *owner;
    unsigned calls,aliases,failures;
    size_t requested,backing;
} r95_pixels;
static void r95_release_backing(void *opaque,uint8_t *data){
    (void)data;AVBufferRef *owner=opaque;av_buffer_unref(&owner);
}
static size_t r95_frame_bytes(const AVFrame *f){
    size_t n=0;
    for(unsigned i=0;i<AV_NUM_DATA_POINTERS;i++)if(f->buf[i])n+=f->buf[i]->size;
    return n;
}
static int r95_pixels_get(r95_pixels *p,AVCodecContext *av,AVFrame *f,int flags,int share){
    p->calls++;
    if(f->format!=AV_PIX_FMT_YUV420P||f->width!=1920||f->height<1080||f->height>1088){p->failures++;return AVERROR(EINVAL);}
    if(!share||!p->owner){
        int rc=avcodec_default_get_buffer2(av,f,flags);
        if(rc<0){p->failures++;return rc;}
        size_t bytes=r95_frame_bytes(f);
        p->requested+=bytes;p->backing+=bytes;
        if(share){
            p->owner=av_frame_clone(f);
            if(!p->owner){p->failures++;return AVERROR(ENOMEM);}
        }
        return 0;
    }
    if(f->width!=p->owner->width||f->height!=p->owner->height){p->failures++;return AVERROR(EINVAL);}
    p->requested+=r95_frame_bytes(p->owner);
    for(unsigned i=0;i<AV_NUM_DATA_POINTERS;i++){
        f->data[i]=p->owner->data[i];f->linesize[i]=p->owner->linesize[i];
        if(p->owner->buf[i]){
            AVBufferRef *owner=av_buffer_ref(p->owner->buf[i]);
            if(!owner){p->failures++;return AVERROR(ENOMEM);}
            /* Independent AVBuffer identities are required by H.264 ref-list
             * construction. The backing references own the same bytes. */
            f->buf[i]=av_buffer_create(owner->data,owner->size,r95_release_backing,owner,0);
            if(!f->buf[i]){av_buffer_unref(&owner);p->failures++;return AVERROR(ENOMEM);}
        }
    }
    f->extended_data=f->data;p->aliases++;return 0;
}
static void r95_pixels_close(r95_pixels *p){av_frame_free(&p->owner);memset(p,0,sizeof *p);}
