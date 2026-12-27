/* Incremental closed-IDR producer. Header-only planner supplies actual
 * display order and DPB membership. The entropy decoder is independent.
 * Neither planner nor prediction worker reads planner's shared pixels. */
static hy90_next r90_next;
static hy93_release r93_release;
static void *r90_opaque;
static AVCodecContext *r90_header;
static AVFrame *r90_frame;
static AVPacket *r90_pkt;
static unsigned r90_header_seen,r90_target_n,r90_meta_peak,r90_first_ready;
static double r90_last_target_pts,r90_last_order_pts;
static r95_pixels r95_plan_pixels;
static int r90_buffer(AVCodecContext *av,AVFrame *f,int flags){
    return r95_pixels_get(&r95_plan_pixels,av,f,flags,1);
}
static void r90_close_plan(void){
    __atomic_store_n(&r90_plan_ctx,NULL,__ATOMIC_RELEASE);
    avcodec_free_context(&r90_header);av_frame_free(&r90_frame);r95_pixels_close(&r95_plan_pixels);av_packet_free(&r90_pkt);
}
static int r90_open_plan(void){
    const AVCodec *codec=avcodec_find_decoder(AV_CODEC_ID_H264);
    if(!codec)return 0;
    r90_header=avcodec_alloc_context3(codec);r90_frame=av_frame_alloc();r90_pkt=av_packet_alloc();
    if(!r90_header||!r90_frame||!r90_pkt)return 0;
    r90_header->thread_count=1;r90_header->thread_type=0;
    r90_header->err_recognition=AV_EF_EXPLODE;
    r90_header->skip_loop_filter=AVDISCARD_ALL;
    r90_header->get_buffer2=r90_buffer;
    r90_header->export_side_data|=AV_CODEC_EXPORT_DATA_FILM_GRAIN;
    av_opt_set_int(r90_header->priv_data,"enable_er",0,0);
    __atomic_store_n(&r90_plan_ctx,r90_header,__ATOMIC_RELEASE);
    return avcodec_open2(r90_header,codec,NULL)>=0;
}
static void r101_report_gop(void){
    if(r101_gop_n)app_log("r101 GOP start=%u n=%u disposable=%u eligible=%u assigned=%u ceiling=%u backlog=%u balance=%u incompatible=%u relative=%u",
        r101_gop_seq,r101_gop_n,r101_gop_disposable,r101_gop_eligible,r101_gop_assigned,
        r101_gop_reasons[1],r101_gop_reasons[2],r101_gop_reasons[3],r101_gop_disposable-r101_gop_eligible,r104_gop_relative);
}
static unsigned r103_unsafe_refs,r103_unsafe_skips;
static unsigned r102_complete;
static int r104_col[180];
static unsigned r104_candidate[180];
static int r151_exact_gate(unsigned,unsigned,unsigned,const unsigned *,unsigned);

int r90_record_header(unsigned id,int col,const unsigned *refs,int unsafe_col,
    int exact_col,unsigned exact_kind,int exact_target,int legacy){
    unsigned seq=r104_discovered;
    if(!r90_stream||id>=180||r93_serial[id]!=seq+1||r90_header_seen)return 0;
    r90_header_seen=1;
    r156_row *tr=r156_at(seq+1);
    if(tr){
        tr->serial=seq+1;tr->flags=R156_HEADER|(unsafe_col?R156_UNSAFE:0)|(legacy?R156_LEGACY:0);
        tr->exact_kind=exact_kind;
        tr->exact_col_serial=exact_col>=0&&exact_col<180?r93_serial[exact_col]:0;
        for(unsigned j=0;j<180;j++)if(refs[j]){
            unsigned k=tr->ref_count++;
            if(k<R156_MAX_REFS)tr->refs[k]=r93_serial[j];
        }
    }
    r103_unsafe_col[id]=!!unsafe_col;
    if(unsafe_col){r103_unsafe_refs++;app_log("r103 temporal/legacy reference B serial=%u slot=%u",seq,id);}
    if(col>=0&&col<180&&!r153_ordinary_col_allowed(r103_unsafe_col[col])){r103_unsafe_skips++;col=-1;}
    if(r149_enabled){
        r149_nodes[id]=(r149_node){r93_serial[id],(int16_t)exact_col,(uint8_t)exact_kind,0};
        r149_legacy+=legacy&&r71_disposable[id];
        /* New exact path only for targets the stock compact planner
         * otherwise cannot admit. Never retroactively change committed refs. */
        if(col<0&&exact_target&&r71_disposable[id]&&exact_col>=0){
            int valid=1;
            for(unsigned j=0;j<180;j++)if(refs[j]&&(!r93_before(j,id)||r71_disposable[j]))valid=0;
            unsigned added=0,why=R149_UNSUPPORTED;r149_requests++;
            if(valid&&!r71_disposable[exact_col]){
                unsigned done=__atomic_load_n(&r149_done_refs,__ATOMIC_ACQUIRE);
                unsigned committed=__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE);
                unsigned chain[R149_CHAIN_MAX]={0};
                why=r149_preview(r149_nodes,180,exact_col,r93_serial[id],committed,
                    r149_planned_refs>done?r149_planned_refs-done:0,chain,&added);
                if(why==R149_READY){
                    int admit=r151_exact_gate(id,seq,committed,chain,added);
                    if(r151_enabled&&!admit){why=R149_BUDGET;added=0;}
                    else for(unsigned k=0;k<added;k++)r149_nodes[chain[k]].exact=1;
                }
            }
            if(tr)tr->exact_reason=why+1;
            r149_reasons[why]++;
            if(why==R149_READY){r149_planned_refs+=added;r149_targets[id]=1;col=exact_col;}
        }
    }
    r104_col[id]=col;r104_candidate[id]=0;
    if(r71_disposable[id]&&col>=0&&r93_before(col,id)&&!r71_disposable[col]){
        for(unsigned j=0;j<180;j++)if(refs[j]&&(!r93_before(j,id)||r71_disposable[j]))return 0;
        r104_candidate[id]=1;memcpy(r75_refs_for[id],refs,sizeof r75_refs_for[id]);
    }
    return 1;
}
/* Diagnostic-only actual active reference-list union, including rejected
 * candidates. This does not claim every listed ref was used by a MB. */
void r156_header_extra(unsigned serial,unsigned slice,unsigned spatial,unsigned weight,
    unsigned build,unsigned supported,unsigned col_supported,unsigned l0,unsigned l1,
    unsigned unknown,const unsigned *refs){
    r156_row *tr=r156_at(serial);if(!tr)return;
    tr->slice_type=slice;tr->spatial=spatial;tr->weight=weight;tr->x264_build=build;
    tr->exact_supported=supported;tr->col_supported=col_supported;tr->list0=l0;tr->list1=l1;tr->unknown_refs=unknown;
    tr->ref_count=0;memset(tr->refs,0,sizeof tr->refs);
    for(unsigned j=0;j<180;j++)if(refs[j]){
        unsigned k=tr->ref_count++;if(k<R156_MAX_REFS)tr->refs[k]=r93_serial[j];
    }
}
static unsigned r105_ms_cost(unsigned k){
    unsigned us=__atomic_load_n(&r105_cost[k],__ATOMIC_ACQUIRE);
    return (us+999)/1000;
}
static r105_prediction r105_estimate(unsigned id,unsigned seq,unsigned cp,unsigned mp){
    unsigned mvd_ms=r105_ms_cost(1),cpu_ms=r105_ms_cost(2),meta=0,refs=0;
    unsigned deadline= (r88_published-r83_position)*33+33;
    if(r105_clock_valid){
        double d=(r88_pts[id]-r105_clock)*1000;
        deadline=d<=0?0:d>2000?2000:(unsigned)d;
    }
    if(r104_candidate[id]){
        unsigned col=r104_col[id];
        for(unsigned j=0;j<180;j++)if(r75_refs_for[id][j]&&!r75_has[j]){
            unsigned pending=0;
            /* Estimate work up to this reference from the committed
               frontier. Already submitted output still has reorder lag. */
            unsigned serial=r93_serial[j],cursor=__atomic_load_n(&r102_complete,__ATOMIC_ACQUIRE);
            if(serial>cursor)for(unsigned k=cursor;k<serial&&k<seq;k++)
                if(!r71_targets[r93_input_order[k%180]])pending++;
            unsigned delay=pending*r105_ms_cost(0)+33;
            if(delay>refs)refs=delay;
            if(j==col&&!r153_skip_raw_owner(j)&&!__atomic_load_n(&r71_captured[j],__ATOMIC_ACQUIRE))meta=delay;
        }
    }
    int cal=vp_r105_mode==2||vp_r105_mode==4;
    int cb=cal?r105_bias[2]:0,mb=cal?r105_bias[r71_disposable[id]?1:0]:0;
    return r105_predict(cp,mp,cpu_ms,r71_disposable[id]?mvd_ms:r105_ms_cost(0),meta,refs,deadline,cb,mb);
}
/* Caller holds r88_guard. Discovery owns all provisional pins until
 * irrevocable assignment; a rejected candidate releases its own pins. */
static unsigned r112_last,r112_n;
static struct r112_sample {unsigned seq,cp,mp,ready,cpu,mvd,due,divert;} r112_samples[32];
static int r116_assignment(unsigned seq,unsigned id,int eligible,int *choose){
    if(!r116_mode)return 1;
    if(seq>=R114_LIMIT){r116_bad++;return 0;}
    struct r116_assignment a={0};
    a.serial=seq+1;a.bytes=r63_len[id];a.pts=r88_pts[id];
    a.flags=!!r71_disposable[id]|(!!r104_candidate[id]<<1)|(!!eligible<<2)|(!!r100_idr[id]<<3);
    struct r114_row *trace=r114_record(seq+1);
    if(!trace){r116_bad++;return 0;}a.poc=trace->poc;a.frame_num=trace->frame_num;
    a.hash=av_crc(av_crc_get_table(AV_CRC_32_IEEE_LE),0,r63_data[id],a.bytes);
    if(r104_candidate[id]){
        a.col=r93_serial[r104_col[id]];
        for(unsigned j=0;j<180;j++)if(r75_refs_for[id][j]){
            if(a.nrefs>=32){r116_bad++;return 0;}
            unsigned v=r93_serial[j],k=a.nrefs++;
            while(k&&a.refs[k-1]>v){a.refs[k]=a.refs[k-1];k--;}a.refs[k]=v;
        }
    }
    if(r116_mode==1){a.choose=!!*choose;r116_plan[seq]=a;r116_count=seq+1;}
    else{
        const struct r116_assignment *b=&r116_plan[seq];
        if(seq>=r116_count||a.serial!=b->serial||a.bytes!=b->bytes||a.hash!=b->hash||
           a.pts!=b->pts||a.poc!=b->poc||a.frame_num!=b->frame_num||a.flags!=b->flags||
           a.col!=b->col||a.nrefs!=b->nrefs||memcmp(a.refs,b->refs,sizeof a.refs)||
           (b->choose&&!eligible)){
            r116_bad++;app_log("r116 replay mismatch serial=%u flags=%u/%u hash=%08lx/%08lx",seq+1,a.flags,b->flags,a.hash,b->hash);return 0;
        }
        *choose=b->choose;
    }
    r116_seen++;return 1;
}
static unsigned r151_cpu_cost(unsigned id){
    unsigned kind=r149_enabled&&r149_targets[id]?R151_CPU_EXACT:R151_CPU_SPATIAL;
    return r151_estimate(&r151_costs,kind,r151_bytes[id],__atomic_load_n(&r99_cpu_us,__ATOMIC_ACQUIRE));
}
static unsigned r151_mvd_cost(unsigned id){
    unsigned k=r71_disposable[id]?1:0;
    return r151_estimate(&r151_costs,k?R151_MVD_DISP:R151_MVD_REF,r151_bytes[id],
        __atomic_load_n(&r105_cost[k],__ATOMIC_ACQUIRE));
}
static unsigned r151_cpu_ref_cost(unsigned id){
    if(r149_enabled&&r149_nodes[id].exact)return r151_estimate(&r151_costs,R151_EXACT_REF,r151_bytes[id],
        __atomic_load_n(&r149_ref_us,__ATOMIC_ACQUIRE));
    return r151_estimate(&r151_costs,R151_CPU_OTHER,r151_bytes[id],2000);
}
/* Precommit only. The original structural closure and five-pending
 * cap run first. A cost refusal keeps the ordinary unmodified MVD route.
 * Compare measured extra reference syntax work with already-known optional
 * and mandatory work. No assumed admission for unknown future frames. */
static int r151_exact_gate(unsigned id,unsigned seq,unsigned committed,const unsigned *chain,unsigned count){
    if(!r151_collect||!count||__atomic_load_n(&r149_done_refs,__ATOMIC_ACQUIRE)<8)return 1;
    unsigned cursor=__atomic_load_n(&r90_cpu_cursor,__ATOMIC_ACQUIRE);
    unsigned completed=__atomic_load_n(&r102_complete,__ATOMIC_ACQUIRE);
    if(cursor>committed||completed>committed||committed>seq||seq-committed>R151_HORIZON||
       committed-cursor>=180||committed-completed>=180)return 1;
    r151_input p={.current_cpu=r151_estimate(&r151_costs,R151_CPU_EXACT,r151_bytes[id],
                      __atomic_load_n(&r99_cpu_us,__ATOMIC_ACQUIRE)),
        .current_mvd=r151_mvd_cost(id),.current_cpu_when_mvd=r151_cpu_ref_cost(id),
        .future_n=seq-committed};
    for(unsigned k=cursor;k<committed;k++){
        unsigned slot=r93_input_order[k%180];
        if(slot>=180||r93_serial[slot]!=k+1)return 1;
        p.pending_cpu+=r71_targets[slot]?r151_cpu_cost(slot):r151_cpu_ref_cost(slot);
    }
    for(unsigned k=completed;k<committed;k++){
        unsigned slot=r93_input_order[k%180];
        if(slot>=180||r93_serial[slot]!=k+1)return 1;
        if(!r71_targets[slot])p.pending_mvd+=r151_mvd_cost(slot);
    }
    for(unsigned k=committed;k<seq;k++){
        unsigned slot=r93_input_order[k%180];
        if(slot>=180||r93_serial[slot]!=k+1)return 1;
        if(r104_candidate[slot]&&r88_pts[slot]>r90_last_target_pts){
            p.optional[p.optional_n++]=(r151_job){r151_cpu_cost(slot),r151_mvd_cost(slot),r151_cpu_ref_cost(slot)};
        }else{
            p.future_mandatory_cpu+=r151_cpu_ref_cost(slot);p.future_mandatory_mvd+=r151_mvd_cost(slot);
        }
    }
    unsigned added_us=0;
    for(unsigned k=0;k<count;k++){
        unsigned slot=chain[k];
        if(slot>=180||r93_serial[slot]<=committed||r93_serial[slot]>seq||
           r149_nodes[slot].exact||r71_disposable[slot])return 1;
        unsigned full=r151_estimate(&r151_costs,R151_EXACT_REF,r151_bytes[slot],
                          __atomic_load_n(&r149_ref_us,__ATOMIC_ACQUIRE));
        unsigned base=r151_cpu_ref_cost(slot);if(full>base)added_us+=full-base;
    }
    int admit=r151_exact_allow(&p,added_us);
    r151_exact_eval++;if(!admit)r151_exact_held++;
    return admit;
}
/* Known work, not fixed share. Bounded by existing slot and planner
 * horizons; caller holds r88_guard and commitments remain irrevocable. */
static int r151_decide(unsigned id,unsigned seq,unsigned cp,unsigned mp,unsigned ready,int waiting,int baseline){
    if(!r151_collect||!r104_defer||!r99_adaptive||!r101_rolling||
       vp_r105_mode||r116_mode)return baseline;
    r151_input p={.cp=cp,.mp=mp,.ready=ready,.capacity=r81_slots,.slope=r104_growth,
        .waiting=!!waiting,.geometry_waiting=!!__atomic_load_n(&r104_geometry_waiting,__ATOMIC_ACQUIRE),
        .texture_full=!!r105_texture_full,.clock_valid=!!r105_clock_valid,.since_swap=48};
    unsigned tail=__atomic_load_n(&r81_tail,__ATOMIC_ACQUIRE),head=__atomic_load_n(&r81_head,__ATOMIC_ACQUIRE);
    p.geom=tail>=head?tail-head:0;
    p.current_cpu=r151_cpu_cost(id);p.current_mvd=r151_mvd_cost(id);
    p.current_cpu_when_mvd=r151_cpu_ref_cost(id);
    unsigned cursor=__atomic_load_n(&r90_cpu_cursor,__ATOMIC_ACQUIRE);
    unsigned completed=__atomic_load_n(&r102_complete,__ATOMIC_ACQUIRE);
    if(cursor>seq||completed>seq||seq-cursor>=180||seq-completed>=180||
       r104_discovered<seq+1||r104_discovered-seq-1>R151_HORIZON)return baseline;
    for(unsigned k=cursor;k<seq;k++){
        unsigned slot=r93_input_order[k%180];
        if(slot>=180||r93_serial[slot]!=k+1)return baseline;
        p.pending_cpu+=r71_targets[slot]?r151_cpu_cost(slot):r151_cpu_ref_cost(slot);
    }
    for(unsigned k=completed;k<seq;k++){
        unsigned slot=r93_input_order[k%180];
        if(slot>=180||r93_serial[slot]!=k+1)return baseline;
        if(!r71_targets[slot])p.pending_mvd+=r151_mvd_cost(slot);
    }
    for(unsigned k=seq+1;k<r104_discovered;k++){
        unsigned slot=r93_input_order[k%180];if(slot>=180||r93_serial[slot]!=k+1)return baseline;
        p.future_n++;
        if(r104_candidate[slot]&&r88_pts[slot]>r90_last_target_pts){
            p.optional[p.optional_n++]=(r151_job){r151_cpu_cost(slot),r151_mvd_cost(slot),r151_cpu_ref_cost(slot)};
        }else{
            p.future_mandatory_mvd+=r151_mvd_cost(slot);p.future_mandatory_cpu+=r151_cpu_ref_cost(slot);
        }
    }
    unsigned meta=0,refs=0,col=r104_col[id];
    for(unsigned j=0;j<180;j++)if(r75_refs_for[id][j]&&!r75_has[j]){
        unsigned need=0,serial=r93_serial[j];
        if(serial>completed)for(unsigned k=completed;k<serial&&k<seq;k++){
            unsigned slot=r93_input_order[k%180];if(slot>=180||r93_serial[slot]!=k+1)return baseline;
            if(!r71_targets[slot])need+=r151_mvd_cost(slot);
        }
        need+=33000;if(need>refs)refs=need;
        if(j==col&&!(r149_enabled&&r149_targets[id])&&!r153_skip_raw_owner(j)&&!__atomic_load_n(&r71_captured[j],__ATOMIC_ACQUIRE))meta=need;
    }
    uint64_t c=r151_max(p.pending_cpu,meta)+p.current_cpu;
    c=r151_max(c,refs)+4000;
    p.current_cpu_ready=(unsigned)c;p.current_mvd_ready=p.pending_mvd+p.current_mvd+33000;
    double d=(r88_pts[id]-r105_clock)*1000000.0;
    p.deadline=d<=0?0:d>2000000?2000000:(unsigned)d;
    r151_result v=r151_choose(&p,baseline,R101_ACCEPT,R101_CEILING,R101_BALANCE,R104_RELATIVE,1);
    r151_evaluated++;r151_events[v.reason]++;
    if(v.reason==R151_DIVERT)r151_swap_held++; /* not active in this revision */
    if(r151_enabled&&v.reason==R151_PROMOTE)return R101_ACCEPT;
    return baseline;
}
static int r104_commit_locked(unsigned seq){
    unsigned id=r93_input_order[seq%180];
    if(id>=180||r93_serial[id]!=seq+1||seq!=__atomic_load_n(&r90_plan_count,__ATOMIC_RELAXED))return R120_RET("planner",id,-1,0);
    if(r100_idr[id]){
        r101_report_gop();r101_gop_seq=seq;r101_gop_n=r101_gop_disposable=r101_gop_eligible=r101_gop_assigned=0;
        memset(r101_gop_reasons,0,sizeof r101_gop_reasons);r104_gop_relative=0;
    }
    r101_gop_n++;r101_gop_disposable+=!!r71_disposable[id];
    if(r116_budget&&r101_hist.count==48){unsigned k=r101_hist.head;r116_cpu_sum-=r116_cpu_cost[k];r116_cpu_cost[k]=0;}
    r101_expire(&r101_hist);
    int choose=0;
    unsigned done0=__atomic_load_n(&r99_cpu_done,__ATOMIC_ACQUIRE),md0=__atomic_load_n(&r99_mvd_done,__ATOMIC_ACQUIRE);
    if(r149_enabled&&r149_nodes[id].exact)__atomic_add_fetch(&r149_committed_refs,1,__ATOMIC_RELEASE);
    unsigned cp0=r90_target_n>done0?r90_target_n-done0:0,ma0=seq-r90_target_n,mp0=ma0>md0?ma0-md0:0;
    cp0+=r149_extra_pending(__atomic_load_n(&r99_cpu_us,__ATOMIC_ACQUIRE));
    r105_prediction pred=r105_estimate(id,seq,cp0,mp0);
    int eligible=r104_candidate[id]&&r88_pts[id]>r90_last_target_pts;
    if(eligible){
        r99_eligible++;r101_gop_eligible++;
        unsigned cpu=__atomic_load_n(&r99_cpu_us,__ATOMIC_ACQUIRE),done=__atomic_load_n(&r99_cpu_done,__ATOMIC_ACQUIRE);
        unsigned cp=r90_target_n>done?r90_target_n-done:0;
        cp+=r149_extra_pending(cpu);
        unsigned md=__atomic_load_n(&r99_mvd_done,__ATOMIC_ACQUIRE),mu=__atomic_load_n(&r99_mvd_us,__ATOMIC_ACQUIRE);
        unsigned ma=seq-r90_target_n,mp=ma>md?ma-md:0,future_mvd=0;
        for(unsigned j=seq+1;j<r104_discovered;j++)if(!r104_candidate[r93_input_order[j%180]])future_mvd++;
        unsigned ready=r88_published-r83_position;
        unsigned now=(unsigned)osGetTime();
        if(!r104_sample_ms){r104_sample_ms=now;r104_sample_ready=ready;}
        else if(now-r104_sample_ms>=250){
            r104_growth=((int)ready-(int)r104_sample_ready)*1000/(int)(now-r104_sample_ms);
            r104_sample_ms=now;r104_sample_ready=ready;
        }
        if(ready>r104_peak_ready)r104_peak_ready=ready;
        int waiting=__atomic_load_n(&r104_cpu_waiting,__ATOMIC_ACQUIRE);
        int reason=r104_choose_limit(&r101_hist,cp,mp,cpu,mu,r104_defer&&r81_queue>8?12:8,future_mvd,ready,r104_growth,waiting,r104_defer,
            r111_cap?r111_cap:r111_adapt(cpu,mu));
        if(r104_defer&&r99_adaptive&&r101_rolling&&(vp_r105_mode==0||vp_r105_mode>=5)){
            unsigned since=r112_last?seq+1-r112_last:48;
            int divert=r112_divert(vp_r105_mode,reason,r105_clock_valid,cp,ready,pred,since);
            if(r112_n<32&&(divert||(seq<90&&reason==R101_ACCEPT&&r105_clock_valid&&pred.cpu>pred.deadline+50)))
                r112_samples[r112_n++]=(struct r112_sample){seq+1,cp,mp,ready,pred.cpu,pred.mvd,pred.deadline,divert};
            if(divert){
                r112_last=seq+1;r105_override[1]++;reason=R101_BALANCE;
            }
        }else if(vp_r105_mode&&r104_defer&&r99_adaptive&&r101_rolling){
            unsigned tail=__atomic_load_n(&r81_tail,__ATOMIC_ACQUIRE),head=__atomic_load_n(&r81_head,__ATOMIC_ACQUIRE);
            int next=vp_r105_mode>=3?
                r105_conservative(&r101_hist,reason,cp,tail>=head?tail-head:0,pred,future_mvd,waiting):
                r105_choose(&r101_hist,reason,cp,tail>=head?tail-head:0,pred,future_mvd,waiting);
            if(next!=reason)r105_override[next==R101_ACCEPT?0:1]++;
            reason=next;
        }
        if(r151_collect)reason=r151_decide(id,seq,cp,mp,ready,waiting,reason);
        choose=r99_adaptive?(r101_rolling?reason==R101_ACCEPT:r99_choose(seq,r90_target_n,done,md,cpu,mu)):
            r90_target_n<(uint64_t)(seq+1)*r96_budget_num/r96_budget_den;
        if(r116_budget&&choose){
            unsigned cost=(cpu+999)/1000;
            /* 48-picture rolling compute allowance; wait is excluded by r99 EWMA. */
            if(r116_cpu_sum+cost>(r101_hist.count+1)*30u||cp*cost>360)choose=0;
        }
        if(!r116_assignment(seq,id,1,&choose))return R120_RET("planner",id,-1,0);
        if(!choose){
            r99_rejected++;unsigned k=reason?reason:R101_BALANCE;r104_reasons[k]++;
            if(k==R104_RELATIVE)r104_gop_relative++;
            r101_gop_reasons[k==R104_RELATIVE?R101_BACKLOG:k]++;
        }else{
            if(cp+1>r99_peak_pending)r99_peak_pending=cp+1;
            if(r149_enabled&&r149_targets[id])r149_assigned_targets++;
            r71_targets[id]=1;r73_col[id]=r104_col[id];r88_job[id]=r90_target_n;
            r81_ids[r90_target_n%180]=id;__atomic_add_fetch(&r90_target_n,1,__ATOMIC_RELEASE);
            r90_last_target_pts=r88_pts[id];r101_gop_assigned++;
            r90_last_meta[r73_col[id]]=seq+1>r90_last_meta[r73_col[id]]?seq+1:r90_last_meta[r73_col[id]];
        }
    }
    if(!eligible&&!r116_assignment(seq,id,0,&choose))return R120_RET("planner",id,-1,0);
    r156_row *tr=r156_at(seq+1);
    if(tr){
        tr->serial=seq+1;tr->pts_ms=r88_pts[id]>=0&&r88_pts[id]<=4294966.0?(unsigned)(r88_pts[id]*1000.0+0.5):UINT32_MAX;tr->bytes=r63_len[id];
        tr->flags|=R156_COMMIT|(r71_disposable[id]?R156_DISPOSABLE:0)|
            (r104_candidate[id]?R156_CANDIDATE:0)|(eligible?R156_ELIGIBLE:0)|(choose?R156_CPU:0)|
            (r149_enabled&&r149_nodes[id].exact?R156_EXACT_REF:0)|(r149_enabled&&r149_targets[id]?R156_EXACT_TARGET:0)|
            (r105_clock_valid?R156_CLOCK:0)|(r100_idr[id]?R156_IDR:0);
        tr->col_serial=r104_col[id]>=0&&r104_col[id]<180?r93_serial[r104_col[id]]:0;
        tr->pred_cpu_ms=pred.cpu;tr->pred_mvd_ms=pred.mvd;tr->deadline_ms=pred.deadline;
        tr->cpu_pending=cp0;tr->mvd_pending=mp0;tr->ready=r88_published-r83_position;
        tr->geometry=__atomic_load_n(&r81_tail,__ATOMIC_ACQUIRE)-r81_drawn;
        tr->commit=r156_stamp();
    }
    if(!choose&&r104_candidate[id]){
        for(unsigned j=0;j<180;j++)if(r75_refs_for[id][j]){
            if(!r90_uses[j])return R120_RET("planner",id,-1,0);
            if(!--r90_uses[j]){struct r118c_life *a=r118c_row(j);if(a)a->uses_zero=svcGetSystemTick();}
        }
        memset(r75_refs_for[id],0,sizeof r75_refs_for[id]);
    }
    r105_commit_ms[id]=(unsigned)osGetTime();
    r105_pred_ms[id]=choose?pred.cpu:pred.mvd;r105_deadline_ms[id]=pred.deadline;r105_deadline_valid[id]=r105_clock_valid;
    struct r114_row *trace=r114_record(seq+1);
    if(trace){trace->flags=1u|(choose?2u:0)|(r71_disposable[id]?4u:0);
        trace->pts=r88_pts[id];trace->deadline=pred.deadline;trace->deadline_valid=r105_clock_valid;trace->commit_ms=r105_commit_ms[id];
        if(choose)trace->ref=r93_serial[r73_col[id]];
    }
    if(r116_budget){
        unsigned k=r101_hist.head,cost=choose?r105_ms_cost(2):0;
        r116_cpu_sum-=r116_cpu_cost[k];r116_cpu_cost[k]=cost;r116_cpu_sum+=cost;
    }
    r101_record(&r101_hist,choose);r71_count=r90_target_n;
    __atomic_store_n(&r90_plan_count,seq+1,__ATOMIC_RELEASE);
    LightEvent_Signal(&r71_event);return 1;
}
static int r104_commit(unsigned seq){
    LightLock_Lock(&r88_guard);int ok=r104_commit_locked(seq);LightLock_Unlock(&r88_guard);return ok;
}
static int r90_plan_receive(unsigned limit){
    int rc;
    while((rc=avcodec_receive_frame(r90_header,r90_frame))==0){
        int id=r93_slot_for_pts(r90_frame->pts);
        if(id<0||r90_frame->pts>=limit||r90_order_n-r83_position>=180||
           r90_frame->decode_error_flags||r90_frame->format!=AV_PIX_FMT_YUV420P||
           r90_frame->width!=1920||r90_frame->height!=1080||
           r88_pts[id]<=r90_last_order_pts){
            app_log("r90 planner order rejected id=%lld count=%u",(long long)id,r90_order_n);
            return 0;
        }
        r88_order[r90_order_n++%180]=id;r90_last_order_pts=r88_pts[id];
        av_frame_unref(r90_frame);
    }
    return rc==AVERROR(EAGAIN)||rc==AVERROR_EOF;
}
static int r90_plan_one(unsigned seq,unsigned id,const hy88_packet *p,int warm){
    unsigned limit=warm&&vp_r101_warm?HY88_WARM_MAX:R51_CAP;
    if(!p->size||p->size>limit||!r66_one_slice(p->data,p->size)||!isfinite(p->pts)){
        app_log("r101 planner AU rejected serial=%u size=%u limit=%u warm=%d",seq,p->size,limit,warm);return R120_RET("planner",id,-1,0);
    }
    r63_data[id]=p->data;r63_len[id]=p->size;r131_slot_buf[id]=p->buf;
    if(r151_collect)r151_bytes[id]=p->size;
    r88_pts[id]=p->pts;r71_disposable[id]=h264_disposable_access(p->data,p->size,0);
    r100_idr[id]=!!(h264_access_flags(p->data,p->size,0)&H264_IDR);
    r90_header_seen=0;
    __atomic_store_n(&r125_alloc.thread,getThreadLocalStorage(),__ATOMIC_RELEASE);
    int alloc_rc=p->buf?r131_bind(r90_pkt,p->buf,p->data,p->size):av_new_packet(r90_pkt,p->size);
    __atomic_store_n(&r125_alloc.thread,NULL,__ATOMIC_RELEASE);
    if(alloc_rc<0){
        r131_plan_fail++;
        r125_alloc.serial=seq+1;r125_alloc.payload=p->size;r125_alloc.rc=alloc_rc;
        R120_FAULT("planner",id,alloc_rc);
        app_log(R125_FORMAT,R125_ARGS);
        return 0;
    }
    if(p->buf)r131_plan_refs++;
    else{memcpy(r90_pkt->data,p->data,p->size);r131_plan_copy+=p->size;}
    r90_pkt->pts=r90_pkt->dts=seq;
    if(!r95_packet(r90_header,id,r90_pkt)){av_packet_unref(r90_pkt);return R120_RET("planner",id,-1,0);}
    int rc=avcodec_send_packet(r90_header,r90_pkt);av_packet_unref(r90_pkt);
    unsigned live[180];
    if(rc<0||!r90_header_seen||!r90_plan_dpb(r90_header,live,seq+1)){
        app_log("r90 planner rejected id=%u rc=%d header=%u",id,rc,r90_header_seen);return R120_RET("planner",id,-1,0);
    }
    /* GPU may recycle only under this same guard. Register dependencies
     * BEFORE publishing the newer DPB live set. */
    LightLock_Lock(&r88_guard);
    int ok=1;
    if(r104_candidate[id]){
        for(unsigned j=0;j<180;j++)if(r75_refs_for[id][j]){
            if(r90_retired[j]&&!r75_has[j]){ok=0;break;}
            r90_uses[j]++;
        }
        if(r104_defer)r90_last_meta[r104_col[id]]=seq+1;
    }
    if(ok){
        for(unsigned j=0;j<180;j++)
            if(r90_ref_live[j]&&!live[j]){
                r93_dead_after[j]=seq+1;
                struct r118c_life *a=r118c_row(j);if(a)a->dpb_dead=svcGetSystemTick();
            }
        memcpy(r90_ref_live,live,sizeof live);
        ok=r90_plan_receive(seq+1);
    }
    if(ok){
        r73_refs+=!r71_disposable[id];
        r93_input_order[seq%180]=id;r104_discovered=seq+1;
        if(!r104_defer)ok=r104_commit_locked(seq);
        else{
            unsigned pending=r104_discovered-__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE);
            if(pending>r104_peak_uncommitted)r104_peak_uncommitted=pending;
        }
    }
    if(!ok)R120_FAULT("planner",id,-1);
    LightLock_Unlock(&r88_guard);
    LightEvent_Signal(&r71_event);return ok;
}
static void r90_collect_meta(void){
    unsigned cursor=__atomic_load_n(&r90_cpu_cursor,__ATOMIC_ACQUIRE),live=0;
    LightLock_Lock(&r88_guard);
    for(unsigned id=0;id<180;id++)if(r69_packed[id]){
        if(!r115_pending_serial[id]&&(__atomic_load_n(&r90_meta_used[id],__ATOMIC_ACQUIRE)||
           (!r90_ref_live[id]&&cursor>=r90_last_meta[id]))){
            if(r121_release(id,0))__atomic_sub_fetch(&r73_live_count,1,__ATOMIC_RELAXED);
        }else live++;
    }
    if(live>r90_meta_peak)r90_meta_peak=live;
    LightLock_Unlock(&r88_guard);
}
/* Packet storage belongs to the decoder thread. A producer call has
 * finished reading an AU before completed is advanced; the CPU cursor
 * is published only after the entropy worker's last read. */
static void r93_collect_packets(unsigned completed){
    unsigned cursor=__atomic_load_n(&r90_cpu_cursor,__ATOMIC_ACQUIRE);
    while(r93_packet_head<completed&&r93_packet_head<cursor){
        unsigned slot=r93_input_order[r93_packet_head%180];
        r131_slot_buf[slot]=NULL;
        r93_release(r90_opaque,slot);
        r63_data[slot]=NULL;r63_len[slot]=0;
        r93_packet_head++;
    }
}
/* Slot identities may be recycled only after MVD output + presentation,
 * all prediction pins, planner DPB eviction and the corresponding CPU
 * DPB operation, CPU output receipt, packet release, and GPU retirement.
 * The actual decoder IDs remain monotonically increasing, never wrap
 * with the compact slots. A stale MVD or FFmpeg ID cannot alias a new AU. */
static int r93_allocate(r51_ctx *c,unsigned seq,unsigned completed,int wait){
    while(!r83_abort()&&!r88_cancel_now()){
        r90_collect_meta();r93_collect_packets(completed);
        unsigned cursor=__atomic_load_n(&r90_cpu_cursor,__ATOMIC_ACQUIRE);
        int slot=-1;
        LightLock_Lock(&r88_guard);
        if(seq-r93_packet_head<180&&r90_order_n-r83_position<180){
            unsigned live=0;
            for(unsigned i=0;i<180;i++){
                unsigned serial=r93_serial[i];
                int free_slot=!serial||(r90_retired[i]&&!r90_ref_live[i]&&!r90_uses[i]&&
                    !r75_has[i]&&!r69_packed[i]&&serial<=r93_packet_head&&
                    cursor>=r93_dead_after[i]&&
                    __atomic_load_n(&r63_seen[i],__ATOMIC_ACQUIRE));
                if(!free_slot)live++;
                else if(slot<0||(!serial&&r93_serial[slot]))slot=i;
            }
            if(slot>=0){
                unsigned i=slot;
                if(r93_serial[i])r93_reuses++;
                if(live+1>r93_peak_slots)r93_peak_slots=live+1;
                r90_meta_used[i]=r90_ref_live[i]=r90_uses[i]=r90_retired[i]=r90_last_meta[i]=0;
                r113_prefix[i]=0;r115_pending_serial[i]=r115_pending_bus[i]=0;
                r93_dead_after[i]=seq+1;
                if(r149_enabled){r149_nodes[i]=(r149_node){0,-1,R149_NONE,0};r149_targets[i]=0;}
                r71_targets[i]=r71_disposable[i]=r71_captured[i]=0;
                r105_commit_ms[i]=r105_pred_ms[i]=r105_deadline_ms[i]=r105_tex_ms[i]=r105_geom_ms[i]=r105_meta_ms[i]=0;
                r73_col[i]=~0u;r63_seen[i]=r63_expected[i]=0;c->seen[i]=0;
                memset(r75_refs_for[i],0,sizeof r75_refs_for[i]);
                __atomic_store_n(&r93_serial[i],seq+1,__ATOMIC_RELEASE);
            }
        }
        LightLock_Unlock(&r88_guard);
        if(slot>=0)return slot;
        if(!wait)return -2;
        LightEvent_WaitTimeout(&r83_signal,2000000);
    }
    return -1;
}
/* 0 = inline control, 1 = core0 worker, 15/30/50 = core1 budget.
 * Only one worker owns packet lifetimes and planner state. The MVD
 * producer publishes a completed frontier after the last input read. */
static unsigned r102_mode=1,r102_actual,r102_warm,r102_stop,r102_done,r102_ok,r102_peak;
static u64 r102_wait_ticks,r102_worker_ticks;
static LightEvent r102_event;
typedef struct {r51_ctx *c;} r102_args;
static int r102_finish_plan(unsigned n){
    int rc=avcodec_send_packet(r90_header,NULL);
    LightLock_Lock(&r88_guard);
    int ok=rc>=0&&r90_plan_receive(n)&&r90_order_n==n;
    for(unsigned j=0;j<180;j++)if(r90_ref_live[j]){
        struct r118c_life *a=r118c_row(j);if(a)a->dpb_dead=svcGetSystemTick();
    }
    memset(r90_ref_live,0,sizeof r90_ref_live);
    LightLock_Unlock(&r88_guard);
    return ok;
}
static void r102_planner(void *opaque){
    r102_args *args=opaque;
    u64 start=svcGetSystemTick();
    unsigned planned=0;int ok=r90_open_plan(),eof=0;if(!ok)R120_FAULT("planner",180,-1);
    while(ok&&(!eof||__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE)<planned)&&!r83_abort()&&!r88_cancel_now()&&!__atomic_load_n(&r102_stop,__ATOMIC_ACQUIRE)){
        unsigned completed=__atomic_load_n(&r102_complete,__ATOMIC_ACQUIRE);
        unsigned committed=__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE);
        if(r104_defer&&committed<planned&&(committed-completed<4||eof)){
            ok=r104_commit(committed);if(!ok)R120_FAULT("planner",r93_input_order[committed%180],-1);LightEvent_Signal(&r102_event);continue;
        }
        if(eof)break;
        unsigned window=(vp_r104_expand||r104_defer)?20:r96_window;
        if(r100_progressive&&completed<12&&window>completed+1)window=completed+1;
        r90_collect_meta();r93_collect_packets(completed);
        if(planned-completed>=window){LightEvent_WaitTimeout(&r102_event,1000000);continue;}
        int slot=r93_allocate(args->c,planned,completed,0);
        if(slot==-2){LightEvent_WaitTimeout(&r102_event,1000000);continue;}
        if(slot<0){R120_FAULT("planner",180,slot);ok=0;break;}
        hy88_packet p={0};
        int warm=__atomic_load_n(&r102_warm,__ATOMIC_ACQUIRE);
        u64 t=svcGetSystemTick();
        /* Required nonblocking fetch = -1; optional = 0. No indefinite
         * network wait inside worker, even on producer cancellation. */
        int got=r90_next(r90_opaque,planned,slot,&p,planned==completed?-1:0,warm);
        r96_input_ticks+=svcGetSystemTick()-t;
        if(got<0){R120_FAULT("input",slot,got);ok=0;break;}
        if(got!=1){
            __atomic_store_n(&r93_serial[slot],0,__ATOMIC_RELEASE);
            if(!got)eof=1;
            else LightEvent_WaitTimeout(&r102_event,1000000);
            continue;
        }
        t=svcGetSystemTick();
        ok=r90_plan_one(planned,slot,&p,warm);
        r96_plan_ticks+=svcGetSystemTick()-t;
        if(!ok)break;
        planned++;
        completed=__atomic_load_n(&r102_complete,__ATOMIC_ACQUIRE);
        unsigned ahead=planned>=completed?planned-completed:0;
        if(ahead>r102_peak)r102_peak=ahead;
        LightEvent_Signal(&r102_event);
    }
    ok=ok&&eof&&planned&&!r83_abort()&&!r88_cancel_now()&&!__atomic_load_n(&r102_stop,__ATOMIC_ACQUIRE);
    if(ok){ok=r102_finish_plan(planned);if(!ok)R120_FAULT("planner",180,-1);}
    r101_report_gop();r90_close_plan();
    r102_worker_ticks=svcGetSystemTick()-start;
    __atomic_store_n(&r102_ok,ok,__ATOMIC_RELEASE);
    if(!ok){R120_FAULT("planner-or-mvd",180,-1);__atomic_store_n(&r71_abort,1,__ATOMIC_RELEASE);}
    __atomic_store_n(&r90_eof,1,__ATOMIC_RELEASE);
    __atomic_store_n(&r102_done,1,__ATOMIC_RELEASE);
    LightEvent_Signal(&r71_event);LightEvent_Signal(&r102_event);
}
static int r90_play(r51_ctx *c,const r51_case *s){
    r112_last=r112_n=0;
    if(r116_mode){
        r116_seen=r116_bad=r116_select_skip=r116_pins=r116_peak_pins=r116_cpu_sum=0;
        if(r116_mode==1)r116_count=0;
        memset(r116_cost,0,sizeof r116_cost);memset(r116_pin_tick,0,sizeof r116_pin_tick);
        memset(r116_cpu_cost,0,sizeof r116_cpu_cost);
        memset(r116_tex,0,sizeof r116_tex);memset(r116_ready,0,sizeof r116_ready);
        memset(r116_draw,0,sizeof r116_draw);memset(r116_consume,0,sizeof r116_consume);
        memset(r116_ref_ready,0,sizeof r116_ref_ready);
    }
    r83_position=r83_pending=r83_done=0;r88_published=r88_consumed=0;
    r83_mvd_wait=r83_upload_time=r83_mvd_end=0;r86_pad_time=0;
    LightEvent_Init(&r83_signal,RESET_ONESHOT);
    while(!__atomic_load_n(&r71_cpu_ready,__ATOMIC_ACQUIRE)&&!r83_abort()&&!r88_cancel_now())
        svcSleepThread(500000);
    int ok=!r83_abort()&&!r88_cancel_now();
    Thread planner=NULL;u32 previous=0,actual_budget=0;int budget_changed=0;
    r102_args args={c};
    r102_actual=r102_complete=r102_warm=r102_stop=r102_done=r102_ok=r102_peak=0;
    r102_wait_ticks=r102_worker_ticks=0;LightEvent_Init(&r102_event,RESET_ONESHOT);
    r104_defer=vp_r104_predict&&r102_mode!=0;
    if(ok&&r102_mode){
        int core=0,allowed=1;
        if(r102_mode>=15){
            core=1;Result get=APT_GetAppCpuTimeLimit(&previous);
            Result set=R_FAILED(get)?get:APT_SetAppCpuTimeLimit(r102_mode);
            budget_changed=R_SUCCEEDED(set);
            if(budget_changed)APT_GetAppCpuTimeLimit(&actual_budget);
            allowed=budget_changed&&actual_budget>=r102_mode;
            app_log("r102 core1 budget requested=%u previous=%lu actual=%lu rc=%08lx",r102_mode,previous,actual_budget,set);
        }
        if(allowed)planner=threadCreate(r102_planner,&args,96*1024,0x32,core,false);
        if(planner)r102_actual=core?actual_budget:1;
        else app_log("r102 planner unavailable mode=%u; inline fallback",r102_mode);
    }
    if(!planner)r104_defer=0;
    if(ok&&!planner)ok=r90_open_plan();
    app_log("r102 planner requested=%u actual=%u",r102_mode,r102_actual);
    if(ok){
        LightLock_Lock(&r88_guard);__atomic_store_n(&r88_active,1,__ATOMIC_RELEASE);LightLock_Unlock(&r88_guard);
    }
    unsigned n=0,planned=0,peak_ahead=0,input_end=0;
    while(ok&&!r83_abort()&&!r88_cancel_now()){
        /* Never block optional look-ahead on network or slot pressure. Only
         * wait for input once all already planned pictures are submitted. */
        unsigned window=r96_window;
        if(r100_progressive&&n<12){
            unsigned ramp=1+n;
            if(window>ramp)window=ramp;
        }
        while(!planner&&!input_end&&planned-n<window&&!r83_abort()&&!r88_cancel_now()){
            int wait=planned==n;
            int slot=r93_allocate(c,planned,n,wait);
            if(slot==-2)break;
            if(slot<0){R120_FAULT("planner",180,slot);ok=0;break;}
            hy88_packet p={0};
            u64 t=svcGetSystemTick();
            int got=r90_next(r90_opaque,planned,slot,&p,wait,c->frames>0);
            r96_input_ticks+=svcGetSystemTick()-t;
            if(got<0){R120_FAULT("input",slot,got);ok=0;break;}
            if(got!=1){
                __atomic_store_n(&r93_serial[slot],0,__ATOMIC_RELEASE);
                if(!got)input_end=1;
                break;
            }
            t=svcGetSystemTick();
            ok=r90_plan_one(planned,slot,&p,c->frames>0);
            r96_plan_ticks+=svcGetSystemTick()-t;
            if(!ok)break;
            planned++;
            if(planned-n>peak_ahead)peak_ahead=planned-n;
            /* A newly discovered IDR is a useful decode frontier. Avoid
             * further optional planning until its preceding AUs are submitted. */
            if(r100_progressive&&r100_idr[slot])break;
        }
        if(!ok||r83_abort()||r88_cancel_now())break;
        if(planner){
            planned=__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE);
            input_end=__atomic_load_n(&r102_done,__ATOMIC_ACQUIRE);
            if(n==planned&&!input_end){
                u64 t=svcGetSystemTick();LightEvent_WaitTimeout(&r102_event,1000000);
                r102_wait_ticks+=svcGetSystemTick()-t;continue;
            }
        }
        if(n==planned){if(input_end)break;continue;}
        unsigned slot=r93_input_order[n%180];
        if(!r71_targets[slot]){
            if(r100_idr[slot]){
                r100_idrs++;
                LightLock_Lock(&r88_guard);
                r100_boundary_pending=1;r100_boundary_seq=n;
                r100_boundary_start=svcGetSystemTick();
                LightLock_Unlock(&r88_guard);
                app_log("r100 IDR submit count=%u serial=%u consumed=%u planned=%u media=%.3f targets=%u cpu_done=%u mvd_done=%u",r100_idrs,n,
                    __atomic_load_n(&r88_consumed,__ATOMIC_ACQUIRE),planned,r88_pts[slot],__atomic_load_n(&r90_target_n,__ATOMIC_ACQUIRE),
                    __atomic_load_n(&r99_cpu_done,__ATOMIC_ACQUIRE),r99_mvd_done);
            }
            r51_packet a={r63_data[slot],r63_len[slot],r100_idr[slot]?2:r71_disposable[slot]?1:0};
            u64 before=c->decode,cap=r71_capture_ticks;
            if(r113_test)r113_time[slot].submit=svcGetSystemTick();
            struct r118_row *r118=r118_row(n+1);
            if(r118)r118->feed_begin=svcGetSystemTick();
            ok=r51_feed(c,s,&a,n);
            r156_row *tr=r156_at(n+1);if(tr)tr->mvd_feed_end=r156_stamp();
            if(r118)r118->feed_end=svcGetSystemTick();
            if(ok){
                unsigned us=(unsigned)(r51_ms(c->decode-before+r71_capture_ticks-cap)*1000.0);
                __atomic_store_n(&r99_mvd_us,r99_ewma(__atomic_load_n(&r99_mvd_us,__ATOMIC_RELAXED),us,20000,150000),__ATOMIC_RELEASE);
                __atomic_add_fetch(&r99_mvd_done,1,__ATOMIC_RELEASE);
                unsigned k=r71_disposable[slot]?1:0;
                __atomic_store_n(&r105_cost[k],r99_ewma(__atomic_load_n(&r105_cost[k],__ATOMIC_RELAXED),us,20000,150000),__ATOMIC_RELEASE);
                if(r151_collect)r151_observe(&r151_costs,k?R151_MVD_DISP:R151_MVD_REF,r63_len[slot],us);
            }
        }
        n++;
        if(planner){
            __atomic_store_n(&r102_warm,c->frames>0,__ATOMIC_RELEASE);
            __atomic_store_n(&r102_complete,n,__ATOMIC_RELEASE);LightEvent_Signal(&r102_event);
        }else {r90_collect_meta();r93_collect_packets(n);}
        if(n==181)app_log("r93 passed former 180-AU boundary in one MVD session, slot=%u reused=%u",slot,r93_reuses);
    }
    if(planner){
        if(!ok||r83_abort()||r88_cancel_now()){
            __atomic_store_n(&r102_stop,1,__ATOMIC_RELEASE);LightEvent_Signal(&r102_event);
        }
        if(threadJoin(planner,10000000000ULL)!=0){
            app_log("r102 planner join timed out");svcExitProcess();
        }
        threadFree(planner);
        planned=__atomic_load_n(&r90_plan_count,__ATOMIC_ACQUIRE);
        ok=ok&&__atomic_load_n(&r102_ok,__ATOMIC_ACQUIRE);
        peak_ahead=r102_peak;
    }else{
        ok=ok&&!r83_abort()&&!r88_cancel_now()&&n>0&&n==planned;
        if(ok)ok=r102_finish_plan(n);
        r101_report_gop();r90_close_plan();
        __atomic_store_n(&r90_eof,1,__ATOMIC_RELEASE);LightEvent_Signal(&r71_event);
    }
    if(budget_changed){
        /* APT rejects restoring the initial zero budget; five is the
         * minimum accepted reservation. No core1 worker survives this point. */
        u32 restore_budget=previous?previous:5,readback=0;
        Result restore=APT_SetAppCpuTimeLimit(restore_budget);
        APT_GetAppCpuTimeLimit(&readback);
        app_log("r102 core1 restore previous=%lu requested=%lu actual=%lu rc=%08lx",previous,restore_budget,readback,restore);
    }
    ok=ok&&!r83_abort()&&!r88_cancel_now()&&n>0&&n==planned;
    app_log("r102 pipeline actual=%u peak=%u producer_wait_ms=%.3f worker_wall_ms=%.3f",r102_actual,peak_ahead,r51_ms(r102_wait_ticks),r51_ms(r102_worker_ticks));
    if(ok)ok=r51_pop(c,s,1);
    if(!ok){R120_FAULT("planner-or-mvd",180,-1);__atomic_store_n(&r71_abort,1,__ATOMIC_RELEASE);}
    r83_mvd_end=svcGetSystemTick();__atomic_store_n(&r83_done,1,__ATOMIC_RELEASE);
    while(ok&&!r83_abort()&&!r88_cancel_now()&&__atomic_load_n(&r88_consumed,__ATOMIC_ACQUIRE)<n){
        r90_collect_meta();r93_collect_packets(n);LightEvent_WaitTimeout(&r83_signal,2000000);
    }
    ok=ok&&!r83_abort()&&!r88_cancel_now()&&!r83_pending_now()&&
       __atomic_load_n(&r88_consumed,__ATOMIC_ACQUIRE)==n;
    LightLock_Lock(&r88_guard);__atomic_store_n(&r88_active,0,__ATOMIC_RELEASE);LightLock_Unlock(&r88_guard);
    if(r118_active)app_log("r118 stage upload_ms=%.3f geometry_copy_ms=%.3f mode=%d fast_copy=%u fallback=%u copy_checks=%u copy_bad=%u",
        r51_ms(r83_upload_time),r51_ms(r81_geometry_copy),r118_mode,r118_copy_fast,r118_copy_fallback,r118_copy_checks,r118_copy_bad);
    app_log("r96 pipeline window=%u peak=%u capture=%u skipped=%u needed=%u conservative=%u plan_ms=%.3f input_ms=%.3f gpu_spare_wait_ms=%.3f",
        (r102_actual&&(vp_r104_expand||r104_defer))?20:r96_window,peak_ahead,r71_capture_count,r96_meta_skipped,r96_meta_needed,r96_meta_conservative,
        r51_ms(r96_plan_ticks),r51_ms(r96_input_ticks),r51_ms(r83_mvd_wait));
    app_log("r104 scheduler predictive=%u discovered=%u committed=%u peak_uncommitted=%u hard=%u relative=%u ceiling=%u balance=%u peak_ready=%u",
        r104_defer,r104_discovered,r90_plan_count,r104_peak_uncommitted,r104_reasons[R104_HARD],r104_reasons[R104_RELATIVE],
        r104_reasons[R101_CEILING],r104_reasons[R101_BALANCE],r104_peak_ready);
    app_log("r104 order samples=%u/%u/%u/%u/%u blocked_ms=%.1f/%.1f/%.1f/%.1f/%.1f peak_behind=%u texture_peak=%u geometry_peak=%u geometry_wait_ms=%.1f",
        r104_blocked[0],r104_blocked[1],r104_blocked[2],r104_blocked[3],r104_blocked[4],
        r51_ms(r104_block_ticks[0]),r51_ms(r104_block_ticks[1]),r51_ms(r104_block_ticks[2]),r51_ms(r104_block_ticks[3]),r51_ms(r104_block_ticks[4]),
        r104_peak_behind,r81_peaktex,r81_peakq,r51_ms(r81_producer_wait));
    if(r95_geometry_check)for(unsigned j=0;j<r112_n;j++){
        struct r112_sample a=r112_samples[j];
        app_log("r112 trace serial=%u cp=%u mp=%u ready=%u cpu=%u mvd=%u deadline=%u divert=%u",
            a.seq,a.cp,a.mp,a.ready,a.cpu,a.mvd,a.due,a.divert);
    }
    app_log("r105 results mode=%d overrides_cpu=%u overrides_mvd=%u samples=%u/%u/%u abs_error_sum=%u/%u/%u bias=%d/%d/%d late=%u/%u/%u missed_ms=%u/%u/%u",
        vp_r105_mode,r105_override[0],r105_override[1],r105_cal_count[0],r105_cal_count[1],r105_cal_count[2],
        r105_cal_abs[0],r105_cal_abs[1],r105_cal_abs[2],r105_bias[0],r105_bias[1],r105_bias[2],
        r105_late[0],r105_late[1],r105_late[2],r105_missed_ms[0],r105_missed_ms[1],r105_missed_ms[2]);
    app_log("r105 starvation low=%u empty=%u hold=%u recovered=%u critical_ms unknown/planner/mvd/cpu/ref/meta/texture/geometry=%u/%u/%u/%u/%u/%u/%u/%u peak_behind=%u",
        r105_trace_count[0],r105_trace_count[1],r105_trace_count[2],r105_trace_count[3],
        r105_critical[0],r105_critical[1],r105_critical[2],r105_critical[3],r105_critical[4],r105_critical[5],r105_critical[6],r105_critical[7],r105_ready_behind);
    app_log("r103 reference compatibility unsafe_refs=%u blocked_colocated=%u",r103_unsafe_refs,r103_unsafe_skips);
    app_log("r100 session idrs=%u idr_ready=%u progressive=%u continuous=%d",r100_idrs,r100_boundary_ready,r100_progressive,vp_r100_continuous);
    app_log("r99 schedule adaptive=%u eligible=%u rejected=%u assigned=%u cpu_done=%u mvd_done=%u cpu_us=%u mvd_us=%u peak_pending=%u",
        r99_adaptive,r99_eligible,r99_rejected,r90_target_n,__atomic_load_n(&r99_cpu_done,__ATOMIC_ACQUIRE),
        r99_mvd_done,__atomic_load_n(&r99_cpu_us,__ATOMIC_ACQUIRE),r99_mvd_us,r99_peak_pending);
    if(r116_mode){
        if(r116_seen!=n||(r116_mode==2&&n!=r116_count))ok=0;
        app_log("r116 replay mode=%d seen=%u expected=%u bad=%u selective_skip=%u pins=%u peak=%u ok=%d",r116_mode,r116_seen,r116_count,r116_bad,r116_select_skip,r116_pins,r116_peak_pins,ok);
    }
    app_log("r90 group finish ok=%d n=%u target=%u first_ready_at=%u consumed=%u uploads=%u meta_peak=%u",
        ok,n,r90_target_n,r90_first_ready,r88_consumed,r81_uploads,r90_meta_peak);
    app_log("r93 rolling n=%u reuse=%u peak_slots=%u packets_released=%u cpu_cursor=%u",n,r93_reuses,r93_peak_slots,r93_packet_head,__atomic_load_n(&r90_cpu_cursor,__ATOMIC_ACQUIRE));
    return ok;
}
int hy90_run(hy90_next next,hy93_release release,void *opaque,unsigned refs){
    if(r88_cancel_now()||!next||!release||!refs||refs>5)return 0;
    r156_trace_epoch();
    r95_diag_reset();r95_geometry_hash=2166136261u;
    r96_meta_skipped=r96_meta_conservative=r96_meta_needed=0;
    r96_plan_wait=r96_plan_ticks=r96_input_ticks=0;
    r99_cpu_done=r99_mvd_done=r99_eligible=r99_rejected=r99_peak_pending=0;
    r100_idrs=r100_boundary_ready=r100_boundary_pending=r100_boundary_seq=0;
    r100_boundary_start=0;memset(r100_idr,0,sizeof r100_idr);
    memset(r103_unsafe_col,0,sizeof r103_unsafe_col);r103_unsafe_refs=r103_unsafe_skips=0;
    memset(&r101_hist,0,sizeof r101_hist);r101_gop_n=r101_gop_seq=r101_gop_disposable=r101_gop_eligible=r101_gop_assigned=0;memset(r101_gop_reasons,0,sizeof r101_gop_reasons);
    r90_stream=1;r71_abort=0;r120_reset();r90_next=next;r93_release=release;r90_opaque=opaque;
    r88_count=r73_n=180;r88_refs=refs;r73_refs=r71_count=0;
    r90_plan_count=r90_eof=r90_cpu_cursor=r90_order_n=r90_target_n=r90_meta_peak=r90_first_ready=0;
    r104_discovered=r104_defer=r104_cpu_waiting=r104_geometry_waiting=0;
    r104_gop_relative=r104_peak_uncommitted=r104_peak_ready=r104_sample_ready=r104_sample_ms=r104_peak_behind=0;
    r104_growth=0;r104_block_last=0;r104_block_kind=0;
    r105_cost[0]=r105_cost[1]=48000;r105_cost[2]=75000;
    r105_cpu_serial=r105_meta_slot=r105_texture_full=0;
    memset(r105_cal_count,0,sizeof r105_cal_count);memset(r105_cal_abs,0,sizeof r105_cal_abs);
    memset(r105_cal_signed,0,sizeof r105_cal_signed);memset(r105_late,0,sizeof r105_late);
    memset(r105_bias,0,sizeof r105_bias);memset(r105_missed_ms,0,sizeof r105_missed_ms);
    memset(r105_override,0,sizeof r105_override);memset(r105_trace_count,0,sizeof r105_trace_count);
    memset(r105_critical,0,sizeof r105_critical);
    r105_low=r105_empty=r105_held=r105_empty_start=r105_last_trace=r105_last_kind=0;
    r105_ready_behind=r105_event_dropped=r105_clock_valid=0;
    memset(r104_reasons,0,sizeof r104_reasons);memset(r104_blocked,0,sizeof r104_blocked);memset(r104_block_ticks,0,sizeof r104_block_ticks);
    memset(r104_candidate,0,sizeof r104_candidate);
    r90_last_target_pts=r90_last_order_pts=-1e30;
    r93_packet_head=r93_reuses=r93_peak_slots=0;
    memset(r131_slot_buf,0,sizeof r131_slot_buf);
    r131_plan_refs=r131_cpu_refs=r131_plan_fail=r131_cpu_fail=0;
    r131_plan_copy=r131_cpu_copy=0;
    memset(r93_serial,0,sizeof r93_serial);
    r152_raw_skipped=r153_unexpected_raw=0;memset(r152_skipped_serial,0,sizeof r152_skipped_serial);
    if(r151_collect){memset(&r151_costs,0,sizeof r151_costs);memset(r151_bytes,0,sizeof r151_bytes);memset(r151_events,0,sizeof r151_events);r151_evaluated=r151_swap_held=r151_exact_eval=r151_exact_held=0;}
    if(r149_enabled){
        memset(r149_nodes,0,sizeof r149_nodes);memset(r149_targets,0,sizeof r149_targets);
        memset(r149_reasons,0,sizeof r149_reasons);
        r149_planned_refs=r149_committed_refs=r149_done_refs=r149_assigned_targets=r149_done_targets=0;
        r149_ref_direct=r149_target_direct=r149_requests=r149_legacy=0;
        r149_ref_us=65000;r149_ref_ticks=0;
    }
    memset(r115_pending_serial,0,sizeof r115_pending_serial);memset(r115_pending_bus,0,sizeof r115_pending_bus);
    memset(r93_input_order,0,sizeof r93_input_order);
    memset(r93_dead_after,0,sizeof r93_dead_after);
    memset(r90_meta_used,0,sizeof r90_meta_used);memset(r90_ref_live,0,sizeof r90_ref_live);
    memset(r90_uses,0,sizeof r90_uses);memset(r90_retired,0,sizeof r90_retired);
    memset(r90_last_meta,0,sizeof r90_last_meta);
    memset(r73_col,255,sizeof r73_col);memset(r75_refs_for,0,sizeof r75_refs_for);
    memset(r71_targets,0,sizeof r71_targets);memset(r71_disposable,0,sizeof r71_disposable);
    int ok=r81_reset(0,0,0);if(!ok)R120_FAULT("setup",180,-1);
    if(ok){
        r88_live_wait=r83_active=r81_live=r71_active=r71_nohash=1;
        r71_verify=0;r73_mode=2;r86_pad=r87_pad=1;r73_schedule=3;
        static const r51_case mode={"r90-stream",1,800,224,1024,0,0};
        static const r51_case native={"r117b-native-hybrid",1,0,0,0,0,0};
        ok=r51_run(r117_live?&native:&mode,NULL,NULL);
        r88_live_wait=r83_active=r81_live=r71_active=r71_nohash=r86_pad=r87_pad=0;
        for(unsigned i=0;i<180;i++)if(r69_packed[i]){
            if(!r121_release(i,1))ok=0;
        }
        hy121_report("epoch-end");
    }
    if(!ok)r120_dump();
    if(r151_collect){
        app_log("r151 planner enabled=%d evaluated=%u promotions=%u swap_held=%u guard=%u pressure=%u deadline=%u work=%u",
            r151_enabled,r151_evaluated,r151_events[R151_PROMOTE],r151_swap_held,r151_events[R151_GUARD],
            r151_events[R151_NO_PRESSURE],r151_events[R151_DEADLINE],r151_events[R151_HORIZON_COST]);
        app_log("r151 exact-cost adaptive=%d evaluated=%u held=%u",r151_enabled,r151_exact_eval,r151_exact_held);
        for(unsigned k=0;k<R151_CLASSES;k++)for(unsigned j=0;j<R151_BINS;j++){
            const r151_bucket *b=&r151_costs.b[k][j];
            if(r151_count(b))app_log("r151 cost cls=%u bin=%u n=%u us=%u abs_error=%u",k,j,r151_count(b),r151_cost(b),b->abs_error);
        }
    }
    if(r152_reuse_exact)app_log("r152 exact reuse raw_skipped=%u projected=%u blocks=%u project_ms=%.3f",
        r152_raw_skipped,r152_exact_views,r152_exact_blocks,r63_ms(r152_exact_ticks));
    if(r152_reuse_exact)app_log("r153 raw scope mode=%d skipped=%u unexpected_raw=%u",
        r152_reuse_exact,r152_raw_skipped,__atomic_load_n(&r153_unexpected_raw,__ATOMIC_ACQUIRE));
    if(r149_enabled&&r149_probe)r149_probe_note(r149_done_refs,r149_done_targets);
    if(r149_enabled)app_log("r149 exact requested=%u ready=%u late=%u unsupported=%u chain=%u budget=%u legacy=%u refs_planned=%u committed=%u done=%u targets_assigned=%u done=%u ref_direct=%u target_direct=%u ref_ms=%.3f ewma_us=%u",
        r149_requests,r149_reasons[0],r149_reasons[1],r149_reasons[2],r149_reasons[3],r149_reasons[4],r149_legacy,
        r149_planned_refs,r149_committed_refs,r149_done_refs,r149_assigned_targets,r149_done_targets,r149_ref_direct,r149_target_direct,
        r51_ms(r149_ref_ticks),r149_ref_us);
    app_log("r131c geometry peak_rect=%u peak_native=%u peak_complex=%u peak_blended=%u peak_objects=%u overflow=%u peak_overflow=%u wait_polls=%u batch_pictures=%u splits=%u queue_peak=%u",
        r131c_peak_rect,r131c_peak_native,r131c_peak_complex,r131c_peak_blend,r131c_peak_objects,
        r131c_large,r131c_peak_overflow,r131c_waits,r131c_batch_pictures,r131c_batches,r81_peakq);
    app_log("r131 decoder refs_plan=%u refs_cpu=%u copy_plan=%llu copy_cpu=%llu fail_plan=%u fail_cpu=%u",
        r131_plan_refs,r131_cpu_refs,(unsigned long long)r131_plan_copy,(unsigned long long)r131_cpu_copy,r131_plan_fail,r131_cpu_fail);
    memset(r131_slot_buf,0,sizeof r131_slot_buf);
    r90_stream=r88_count=r73_n=r73_mode=r71_count=r75_mode=r78_mode=r74_flags=r80_bins=r80_timed=r81_defer=0;
    return ok;
}
