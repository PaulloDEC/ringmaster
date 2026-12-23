#include "/home/claude/ringmaster/tools/music_compare/analyse.c"
#define main rm
#include "/home/claude/ringmaster/modules/music/test/render.c"
#undef main
MStyle *cl_load(const char *d, const char *f) { return load(d, f); }
void cl_render(MStyle *s, LogEv *e, int n, int solo, int16_t *o, int fr) { Log l = { n, n, e }; replay(s, &l, solo, 30.0*44100, 0, o, fr); }
void cl_compare(MStyle *s, LogEv *e, int n, const float *rec, int nrec, int rate, const char *dir, double sec){ Log l={n,n,e}; Result r={0}; int fr=(int)((sec+1.5)*44100); int16_t*a=calloc(fr,4),*b=calloc(fr,4); MTemplate t; tpl(dir,&t); check_notes(s,&t,&l,sec,&r,stdout); compare(s,&l,rec,nrec,rate,sec,a,b,fr,&r,stdout); printf("==> alike %.0f%%, tone %.1f dB, loudness %+.1f dB, waveform %.3f, notes wrong %d\n",r.match,r.dist,r.gain,r.corr,r.foreign+r.missing+r.odd); fflush(stdout); }
