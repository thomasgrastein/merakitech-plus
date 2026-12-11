/* merakiplus_nfc — CoffeeSense tag reader for Meraki+ (docs/nfc-plan.md §4–§6, §14).
 *
 * A small helper process, started by the UI (merakiplus) from its release directory. It owns everything that touches
 * the NFC reader and everything that touches the payload key; the UI only ever receives decoded, normalized fields.
 *
 *   merakiplus (UI) --stdin: "poll on|off", "roast …", "diag", "quit"--> merakiplus_nfc --/dev/i2c-1 @0x3F--> reader <-> tag
 *                   <--stdout: one JSON event per line------
 *
 *   merakiplus_nfc              daemon (above). Starts with polling OFF.
 *   merakiplus_nfc keycheck     runs the key provider only: {"ev":"key","key":"stock|vendor|file|none"}; exit 0 = a key
 *   merakiplus_nfc decode FILE  decodes a .mct dump, a 1024-byte raw dump or the 320-byte payload like a tap would
 *   merakiplus_nfc --selftest   AES / Base64 / JSON / normalization / ELF key-provider unit tests
 *
 * ONE WRITE. The recipe (sectors 1..15) is only ever read. The one thing this program can write is Meraki+'s own 16-byte
 * record in block 1 (sector 0, never read or written by the stock UI or the CoffeeSense writer; §14): the roast date, and
 * only after the UI's "roast" command, i.e. a tap on SAVE. ext_put() has the block number as a constant; it runs only on
 * the tag with the commanded UID and payload, and only when blocks 1 and 2 are blank or block 1 already holds our record
 * (a MAD or anything else is left alone). The write is read back. There is no Ultralight write, no value-block command, no
 * trailer update and no key change; tests/test_nfc.py runs the driver against a chip model that aborts on any write
 * command other than "block 1, authenticated to sector 0".
 *
 * KEY. The CoffeeSense payload key is not in this repository and never will be. It is looked up at run time, by symbol
 * name, in the stock program that is already on the owner's machine (§6.2), kept in this process's memory only and
 * never written anywhere: not to stdout/stderr, not to a file, not into a diagnostic. The process is marked non-dumpable.
 *
 * EXCLUSIVITY. The stock UI opens /dev/i2c-1 and keeps it open without locking. Before every bus session this helper
 * checks that no stock process (exe = /customer/demo_v9) is running unless it is stopped (state T); otherwise it reports
 * "busy" and does not touch the bus. Every session starts with a soft reset and a full configuration (stock may have
 * been stopped mid-transaction) and ends with Crypto1 off, the antenna off and the chip idle. gpio0 (the reader enable,
 * set by /customer/demo.sh) is read, never written. */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

#define NFC_I2C_DEV   "/dev/i2c-1"
#define NFC_I2C_ADDR  0x3F
#define NFC_I2C_SLAVE 0x0703          /* <linux/i2c-dev.h> I2C_SLAVE */
#define GPIO0_VALUE   "/sys/class/gpio/gpio0/value"
#define STOCK_EXE     "/customer/demo_v9"
#define VENDOR_EXE    "/new_customer/merakiplus/boot/demo_v9.vendor"
#define KEY_FILE      "/new_customer/merakiplus/nfc.key"
#define ELF_MAX       (8u<<20)        /* the stock program is ~1.8 MiB */
#define ELF_MAX_SECT  128             /* the analysed builds have 37 sections */
#define ELF_MAX_SYMS  (1u<<17)        /* ... and ~6800 symbols */
#define POLL_MS       250
#define REPROBE_MS    10000
#define FAILS_ABSENT  5
#define PAYLOAD_N     320             /* blocks 4..29 without the sector trailers: 20 x 16 bytes */

static int64_t now_ms(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (int64_t)t.tv_sec*1000+t.tv_nsec/1000000; }
static void sleep_us(long us){ struct timespec t={us/1000000,(us%1000000)*1000}; while(nanosleep(&t,&t)!=0&&errno==EINTR){} }
static void wipe(void*p,size_t n){ volatile uint8_t*v=(volatile uint8_t*)p; while(n--) *v++=0; }

/* ---------------------------------------------------------------------------------------------------------------------
 * paths. The test build (MERAKIPLUS_NFC_FAKE) prefixes every system path with $MERAKIPLUS_NFC_ROOT so tests can supply
 * a mock /customer, /new_customer, /proc and /sys. The shipped binary uses the real paths only. */
#ifdef MERAKIPLUS_NFC_FAKE
static const char* P(const char*p){
    static char b[4][512]; static int k; const char*r=getenv("MERAKIPLUS_NFC_ROOT");
    if(!r||!*r) return p;
    char*o=b[k++&3]; snprintf(o,512,"%s%s",r,p); return o;
}
#else
#define P(p) (p)
#endif

/* =====================================================================================================================
 * AES-128 decryption (FIPS-197), CBC (SP 800-38A). Tables are computed at start from the field arithmetic, so the
 * source carries no large constant tables. Verified by --selftest against the published vectors. */
static uint8_t SB[256], ISB[256];
static uint8_t gmul(uint8_t a,uint8_t b){ uint8_t p=0; while(b){ if(b&1) p^=a; a=(uint8_t)((a<<1)^((a&0x80)?0x1B:0)); b>>=1; } return p; }
static void aes_init(void){
    for(int x=0;x<256;x++){
        uint8_t inv=0; if(x){ uint8_t r=1,b=(uint8_t)x; int e=254; while(e){ if(e&1) r=gmul(r,b); b=gmul(b,b); e>>=1; } inv=r; }
        uint8_t s=inv; for(int k=1;k<5;k++) s^=(uint8_t)((inv<<k)|(inv>>(8-k)));
        s^=0x63; SB[x]=s; ISB[s]=(uint8_t)x;
    }
}
typedef struct { uint8_t rk[176]; } AesKey;
static void aes_expand(AesKey*k,const uint8_t key[16]){
    memcpy(k->rk,key,16); uint8_t rc=1;
    for(int i=16;i<176;i+=4){
        uint8_t t[4]; memcpy(t,k->rk+i-4,4);
        if(i%16==0){ uint8_t u=t[0]; t[0]=(uint8_t)(SB[t[1]]^rc); t[1]=SB[t[2]]; t[2]=SB[t[3]]; t[3]=SB[u]; rc=gmul(rc,2); }
        for(int j=0;j<4;j++) k->rk[i+j]=(uint8_t)(k->rk[i-16+j]^t[j]);
    }
}
static void aes_decrypt_block(const AesKey*k,const uint8_t in[16],uint8_t out[16]){
    uint8_t s[16],t[16]; for(int i=0;i<16;i++) s[i]=(uint8_t)(in[i]^k->rk[160+i]);
    for(int r=9;r>=0;r--){
        for(int c=0;c<4;c++) for(int row=0;row<4;row++) t[((c+row)%4)*4+row]=s[c*4+row];   /* InvShiftRows */
        for(int i=0;i<16;i++) s[i]=(uint8_t)(ISB[t[i]]^k->rk[r*16+i]);                    /* InvSubBytes + AddRoundKey */
        if(r) for(int c=0;c<4;c++){                                                        /* InvMixColumns */
            uint8_t a0=s[c*4],a1=s[c*4+1],a2=s[c*4+2],a3=s[c*4+3];
            s[c*4]  =(uint8_t)(gmul(a0,14)^gmul(a1,11)^gmul(a2,13)^gmul(a3,9));
            s[c*4+1]=(uint8_t)(gmul(a0,9)^gmul(a1,14)^gmul(a2,11)^gmul(a3,13));
            s[c*4+2]=(uint8_t)(gmul(a0,13)^gmul(a1,9)^gmul(a2,14)^gmul(a3,11));
            s[c*4+3]=(uint8_t)(gmul(a0,11)^gmul(a1,13)^gmul(a2,9)^gmul(a3,14));
        }
    }
    memcpy(out,s,16); wipe(s,16); wipe(t,16);
}
static void aes_cbc_decrypt(const AesKey*k,const uint8_t iv[16],const uint8_t*in,size_t n,uint8_t*out){
    uint8_t prev[16],cur[16]; memcpy(prev,iv,16);
    for(size_t o=0;o+16<=n;o+=16){
        memcpy(cur,in+o,16); aes_decrypt_block(k,cur,out+o);
        for(int i=0;i<16;i++) out[o+i]^=prev[i];
        memcpy(prev,cur,16);
    }
    wipe(prev,16); wipe(cur,16);
}

/* =====================================================================================================================
 * Base64 (RFC 4648, standard alphabet, '=' padding, strict), CRC-32 (IEEE) for the payload id, CRC_A (ISO 14443-3). */
static int b64v(int c){
    if(c>='A'&&c<='Z') return c-'A'; if(c>='a'&&c<='z') return c-'a'+26; if(c>='0'&&c<='9') return c-'0'+52;
    if(c=='+') return 62; if(c=='/') return 63; return -1;
}
/* returns the decoded length, or -1 */
static int b64_decode(const char*s,size_t n,uint8_t*out,size_t cap){
    if(n==0||n%4) return -1;
    size_t o=0;
    for(size_t i=0;i<n;i+=4){
        int v[4],pad=0;
        for(int j=0;j<4;j++){
            int c=(unsigned char)s[i+j];
            if(c=='='){ if(i+4!=n||j<2) return -1; pad++; v[j]=0; continue; }
            if(pad) return -1;
            v[j]=b64v(c); if(v[j]<0) return -1;
        }
        uint32_t w=(uint32_t)v[0]<<18|(uint32_t)v[1]<<12|(uint32_t)v[2]<<6|(uint32_t)v[3];
        uint8_t b[3]={(uint8_t)(w>>16),(uint8_t)(w>>8),(uint8_t)w};
        if(pad==2&&(b[1]|b[2])) return -1;          /* non-canonical trailing bits */
        if(pad==1&&b[2]) return -1;
        for(int j=0;j<3-pad;j++){ if(o>=cap) return -1; out[o++]=b[j]; }
    }
    return (int)o;
}
static uint32_t crc32_ieee(const uint8_t*d,size_t n){
    uint32_t c=0xFFFFFFFFu; for(size_t i=0;i<n;i++){ c^=d[i]; for(int k=0;k<8;k++) c=(c>>1)^(0xEDB88320u&(0u-(c&1))); } return ~c;
}
static uint16_t crc_a(const uint8_t*d,size_t n){
    uint16_t crc=0x6363;
    for(size_t i=0;i<n;i++){ uint8_t b=(uint8_t)(d[i]^(crc&0xFF)); b=(uint8_t)(b^(b<<4)); crc=(uint16_t)((crc>>8)^((uint16_t)b<<8)^((uint16_t)b<<3)^(b>>4)); }
    return crc;
}

/* =====================================================================================================================
 * CoffeeSense payload: a flat JSON object with 17 members (docs/stock-coffeesense-nfc.md). Strict, bounded parser:
 * one object, at most 32 members, no nesting, strings at most 240 bytes, numbers as decimal fixed point (no floating
 * point), names matched case-insensitively, the first occurrence wins, anything after the closing brace is ignored
 * (stock does not check the PKCS#7 padding either). */
enum { F_GS=0, F_PW, F_BT, F_BW, F_N1, F_N2, F_O1, F_O2, F_O3, F_F1, F_F2, F_F3, F_EL, F_PR, F_CT, F_RL, F_BGN, NF };
static const char*const FNAME[NF]={"gs","pw","bt","bw","n1","n2","o1","o2","o3","f1","f2","f3","el","pr","ct","rl","bgn"};
enum { JT_NONE=0, JT_STR, JT_NUM, JT_OTHER };
typedef struct {
    int type;
    char s[244]; int slen, bad_utf8;       /* JT_STR: decoded bytes */
    int neg; long ip; int d1;              /* JT_NUM: |value| = ip + d1/10 + ..., neg = negative and non-zero */
} JVal;
typedef struct { JVal f[NF]; int seen[NF]; } CsRaw;

static const char* js_ws(const char*p,const char*e){ while(p<e&&(*p==' '||*p=='\t'||*p=='\n'||*p=='\r')) p++; return p; }
static int utf8_put(char*o,int*n,int cap,uint32_t cp){
    uint8_t b[4]; int k;
    if(cp<0x80){ b[0]=(uint8_t)cp; k=1; }
    else if(cp<0x800){ b[0]=(uint8_t)(0xC0|cp>>6); b[1]=(uint8_t)(0x80|(cp&0x3F)); k=2; }
    else if(cp<0x10000){ b[0]=(uint8_t)(0xE0|cp>>12); b[1]=(uint8_t)(0x80|((cp>>6)&0x3F)); b[2]=(uint8_t)(0x80|(cp&0x3F)); k=3; }
    else { b[0]=(uint8_t)(0xF0|cp>>18); b[1]=(uint8_t)(0x80|((cp>>12)&0x3F)); b[2]=(uint8_t)(0x80|((cp>>6)&0x3F)); b[3]=(uint8_t)(0x80|(cp&0x3F)); k=4; }
    if(*n+k>cap) return 0; memcpy(o+*n,b,(size_t)k); *n+=k; return 1;
}
static int hex4(const char*p,const char*e,uint32_t*v){
    if(e-p<4) return 0; *v=0;
    for(int i=0;i<4;i++){ int c=p[i],d=(c>='0'&&c<='9')?c-'0':(c>='a'&&c<='f')?c-'a'+10:(c>='A'&&c<='F')?c-'A'+10:-1; if(d<0) return 0; *v=*v<<4|(uint32_t)d; }
    return 1;
}
/* strict UTF-8 validity (no overlongs, no surrogates, <= U+10FFFF) */
static int utf8_valid(const uint8_t*s,int n){
    for(int i=0;i<n;){
        uint8_t c=s[i]; int k; uint32_t cp;
        if(c<0x80){ i++; continue; }
        if(c>=0xC2&&c<=0xDF){ k=1; cp=c&0x1F; }
        else if(c>=0xE0&&c<=0xEF){ k=2; cp=c&0x0F; }
        else if(c>=0xF0&&c<=0xF4){ k=3; cp=c&0x07; }
        else return 0;
        if(i+k>=n) return 0;
        for(int j=1;j<=k;j++){ if((s[i+j]&0xC0)!=0x80) return 0; cp=cp<<6|(s[i+j]&0x3F); }
        if((k==2&&cp<0x800)||(k==3&&(cp<0x10000||cp>0x10FFFF))||(cp>=0xD800&&cp<=0xDFFF)) return 0;
        i+=k+1;
    }
    return 1;
}
/* a JSON string at *pp (after the opening quote) -> decoded bytes in o, length in *olen. Returns 0 on a syntax error. */
static int js_string(const char**pp,const char*e,char*o,int cap,int*olen){
    const char*p=*pp; int n=0;
    while(p<e&&*p!='"'){
        if(*p=='\\'){
            p++; if(p>=e) return 0;
            char c=*p++;
            if(c=='u'){
                uint32_t cp; if(!hex4(p,e,&cp)) return 0; p+=4;
                if(cp>=0xD800&&cp<=0xDBFF){                          /* a surrogate pair */
                    uint32_t lo; if(e-p<6||p[0]!='\\'||p[1]!='u'||!hex4(p+2,e,&lo)||lo<0xDC00||lo>0xDFFF) return 0;
                    p+=6; cp=0x10000+((cp-0xD800)<<10)+(lo-0xDC00);
                } else if(cp>=0xDC00&&cp<=0xDFFF) return 0;
                if(!utf8_put(o,&n,cap,cp)) return 0;
            } else {
                char r=c=='"'?'"':c=='\\'?'\\':c=='/'?'/':c=='b'?'\b':c=='f'?'\f':c=='n'?'\n':c=='r'?'\r':c=='t'?'\t':0;
                if(!r) return 0; if(n>=cap) return 0; o[n++]=r;
            }
        } else { if(n>=cap) return 0; o[n++]=*p++; }
    }
    if(p>=e) return 0;
    *pp=p+1; *olen=n; return 1;
}
/* a JSON number -> neg / integer part (capped) / first decimal digit, exponent applied by moving the decimal point */
static int js_number(const char**pp,const char*e,JVal*v){
    const char*p=*pp; char dig[48]; int nd=0,ni=0,neg=0,ex=0;
    if(p<e&&*p=='-'){ neg=1; p++; }
    if(p>=e||!isdigit((unsigned char)*p)) return 0;
    if(*p=='0'){ dig[nd++]='0'; ni=1; p++; }
    else while(p<e&&isdigit((unsigned char)*p)){ if(nd<40) dig[nd++]=*p; else return 0; ni++; p++; }
    if(p<e&&*p=='.'){
        p++; if(p>=e||!isdigit((unsigned char)*p)) return 0;
        while(p<e&&isdigit((unsigned char)*p)){ if(nd<40) dig[nd++]=*p; p++; }
    }
    if(p<e&&(*p=='e'||*p=='E')){
        p++; int es=1; if(p<e&&(*p=='+'||*p=='-')){ if(*p=='-') es=-1; p++; }
        if(p>=e||!isdigit((unsigned char)*p)) return 0;
        while(p<e&&isdigit((unsigned char)*p)){ if(ex<1000) ex=ex*10+(*p-'0'); p++; }
        ex*=es;
    }
    int pt=ni+(ex>40?40:(ex<-40?-40:ex));
    long ip=0; int d1=0, nz=0;
    for(int i=0;i<nd;i++) if(dig[i]!='0') nz=1;
    for(int i=0;i<pt;i++){ int d=i<nd?dig[i]-'0':0; ip=ip*10+d; if(ip>999999){ ip=999999; } }
    if(pt>=0&&pt<nd) d1=dig[pt]-'0';
    v->type=JT_NUM; v->neg=neg&&nz; v->ip=ip; v->d1=d1;
    *pp=p; return 1;
}
static int lit(const char**pp,const char*e,const char*w){ size_t n=strlen(w); if((size_t)(e-*pp)<n||memcmp(*pp,w,n)) return 0; *pp+=n; return 1; }
/* returns 0 = ok, 1 = not a (complete, flat) JSON object, 2 = fewer than 17 of the names */
static int cs_parse(const char*p,size_t len,CsRaw*cs){
    const char*e=p+len; memset(cs,0,sizeof *cs);
    p=js_ws(p,e); if(p>=e||*p!='{') return 1; p++;
    p=js_ws(p,e); int members=0;
    if(p<e&&*p=='}') return 2;
    for(;;){
        p=js_ws(p,e); if(p>=e||*p!='"') return 1; p++;
        char name[244]; int nl; if(!js_string(&p,e,name,(int)sizeof name-1,&nl)) return 1; name[nl]=0;
        p=js_ws(p,e); if(p>=e||*p!=':') return 1; p++; p=js_ws(p,e); if(p>=e) return 1;
        JVal v; memset(&v,0,sizeof v);
        if(*p=='"'){ p++; if(!js_string(&p,e,v.s,240,&v.slen)) return 1; v.s[v.slen]=0; v.type=JT_STR; v.bad_utf8=!utf8_valid((const uint8_t*)v.s,v.slen); }
        else if(*p=='-'||isdigit((unsigned char)*p)){ if(!js_number(&p,e,&v)) return 1; }
        else if(lit(&p,e,"true")||lit(&p,e,"false")||lit(&p,e,"null")) v.type=JT_OTHER;
        else return 1;                                                    /* nested object/array or garbage */
        if(++members>32) return 1;
        for(int k=0;k<NF;k++) if((int)strlen(FNAME[k])==nl&&!strcasecmp(FNAME[k],name)&&!cs->seen[k]){ cs->f[k]=v; cs->seen[k]=1; break; }
        p=js_ws(p,e); if(p>=e) return 1;
        if(*p==','){ p++; continue; }
        if(*p=='}') break;
        return 1;
    }
    for(int k=0;k<NF;k++) if(!cs->seen[k]) return 2;
    return 0;
}

/* ---- normalization (§5.4 / the contract with the UI): numbers as integers (pw in tenths), text sanitized ---- */
typedef struct { int has[4]; long num[4]; char t[NF][72]; } CsNorm;
static void text_clean(const JVal*v,char out[72]){
    out[0]=0; if(v->type!=JT_STR||v->bad_utf8) return;
    char b[244]; int n=0, sp=0;
    for(int i=0;i<v->slen;i++){
        uint8_t c=(uint8_t)v->s[i];
        if(c=='\t'||c=='\n'||c=='\r'||c==' '){ sp=1; continue; }
        if(c<0x20||c==0x7F) continue;
        if(c==0xC2&&i+1<v->slen&&(uint8_t)v->s[i+1]>=0x80&&(uint8_t)v->s[i+1]<=0x9F){ i++; continue; }   /* C1 controls */
        if(sp&&n){ b[n++]=' '; } sp=0;
        b[n++]=(char)c;
    }
    if(n>64){ n=64; while(n>0&&((uint8_t)b[n]&0xC0)==0x80) n--; }       /* cut on a character boundary */
    while(n>0&&b[n-1]==' ') n--;
    b[n]=0;
    if(!strcmp(b,"00")) return;
    memcpy(out,b,(size_t)n+1);
}
static int all_digits(const char*s,int lo,int hi){ int n=(int)strlen(s); if(n<lo||n>hi) return 0; for(int i=0;i<n;i++) if(!isdigit((unsigned char)s[i])) return 0; return 1; }
static int bgn_ok(const char*s){      /* ^\d{1,2}(\.\d{1,2}){1,2}$ */
    int parts=0; const char*p=s;
    for(;;){ int d=0; while(isdigit((unsigned char)*p)){ d++; p++; } if(d<1||d>2) return 0; parts++; if(!*p) break; if(*p!='.') return 0; p++; }
    return parts>=2&&parts<=3;
}
static void cs_normalize(const CsRaw*r,CsNorm*o){
    memset(o,0,sizeof *o);
    for(int k=0;k<4;k++){
        const JVal*v=&r->f[k]; if(v->type!=JT_NUM||v->neg) continue;
        long x=(k==F_PW)?v->ip*10+v->d1:v->ip; if(x>999999) x=999999;
        o->has[k]=1; o->num[k]=x;
    }
    for(int k=F_N1;k<NF;k++) text_clean(&r->f[k],o->t[k]);
    if(o->t[F_EL][0]){ if(all_digits(o->t[F_EL],1,6)&&atol(o->t[F_EL])<=9999) snprintf(o->t[F_EL],72,"%ld",atol(o->t[F_EL])); else o->t[F_EL][0]=0; }
    for(int k=F_PR;k<=F_RL;k++){
        const char*s=o->t[k]; int ok=strlen(s)==1&&(k==F_CT?(s[0]=='0'||s[0]=='1'):(s[0]>='1'&&s[0]<='7'));
        if(!ok) o->t[k][0]=0;
    }
    if(o->t[F_BGN][0]&&!bgn_ok(o->t[F_BGN])) o->t[F_BGN][0]=0;
}

/* =====================================================================================================================
 * key provider (§6). Candidates in order: the stock program in slot A, the installer's backup of the vendor program
 * from slot B, a user-supplied key file. The key is found by SYMBOL NAME (the address differs between builds) and the
 * structure is checked without any secret: `iv` directly after `key`, both 16-byte data objects with file contents,
 * identical, not a constant run, and the program has the NFC functions decrypt_aes and app_nfc_thread. */
enum { KS_NONE=0, KS_STOCK, KS_VENDOR, KS_FILE };
static const char*const KS_NAME[4]={"none","stock","vendor","file"};
static struct { int src, confirmed; AesKey ek; uint8_t iv[16]; } K;

static uint32_t rd32(const uint8_t*d){ return (uint32_t)d[0]|(uint32_t)d[1]<<8|(uint32_t)d[2]<<16|(uint32_t)d[3]<<24; }
static uint16_t rd16(const uint8_t*d){ return (uint16_t)(d[0]|d[1]<<8); }
enum { EK_OK=0, EK_HDR, EK_SECT, EK_NOSYMTAB, EK_SYMS, EK_NOKEY, EK_SIZE, EK_SECTION, EK_RANGE, EK_ADJ, EK_DIFF, EK_CONST, EK_NOFUNC, EK_DUP };
/* out = the 16 key bytes (also the IV). The caller wipes it. */
static int elf_find_key(const uint8_t*d,size_t n,uint8_t out[16]){
    if(n<52||memcmp(d,"\177ELF",4)||d[4]!=1||d[5]!=1) return EK_HDR;          /* ELF32, little endian */
    if(rd16(d+18)!=40) return EK_HDR;                                           /* EM_ARM */
    uint32_t shoff=rd32(d+32); uint16_t shes=rd16(d+46), shn=rd16(d+48);
    if(shes!=40||shn<2||shn>ELF_MAX_SECT||shoff>n||(uint64_t)shoff+(uint64_t)shn*40>n) return EK_SECT;
    const uint8_t*sh=d+shoff; int symtab=-1;
    for(int i=0;i<shn;i++) if(rd32(sh+i*40+4)==2){ if(symtab>=0) return EK_SECT; symtab=i; }
    if(symtab<0) return EK_NOSYMTAB;
    const uint8_t*st=sh+symtab*40; uint32_t so=rd32(st+16), ss=rd32(st+20), link=rd32(st+24), ses=rd32(st+36);
    if(ses!=16||link>=shn||(uint64_t)so+ss>n||ss/16>ELF_MAX_SYMS||ss%16) return EK_SYMS;
    const uint8_t*str=sh+link*40; uint32_t sto=rd32(str+16), sts=rd32(str+20);
    if(rd32(str+4)!=3||(uint64_t)sto+sts>n||sts==0) return EK_SYMS;
    int64_t kv=-1, iv=-1; int kx=-1, ivx=-1, fdec=0, fthr=0;
    for(uint32_t i=0;i<ss/16;i++){
        const uint8_t*s=d+so+i*16; uint32_t nm=rd32(s), val=rd32(s+4), sz=rd32(s+8); uint8_t info=s[12]; uint16_t ndx=rd16(s+14);
        if(nm>=sts) continue;
        const char*name=(const char*)d+sto+nm; size_t room=sts-nm; if(!memchr(name,0,room)) continue;
        int typ=info&15;
        if(typ==2&&!strcmp(name,"decrypt_aes")) fdec=1;
        else if(typ==2&&!strcmp(name,"app_nfc_thread")) fthr=1;
        else if(!strcmp(name,"key")||!strcmp(name,"iv")){
            int isk=name[0]=='k';
            if(typ!=1) continue;
            if(sz!=16) return EK_SIZE;
            if((isk&&kv>=0&&kv!=val)||(!isk&&iv>=0&&iv!=val)) return EK_DUP;
            if(isk){ kv=val; kx=ndx; } else { iv=val; ivx=ndx; }
        }
    }
    if(kv<0||iv<0) return EK_NOKEY;
    if(!fdec||!fthr) return EK_NOFUNC;
    if(iv!=kv+16) return EK_ADJ;
    uint32_t off[2]; int64_t vals[2]={kv,iv}; int idx[2]={kx,ivx};
    for(int j=0;j<2;j++){
        if(idx[j]<=0||idx[j]>=shn) return EK_SECTION;
        const uint8_t*s=sh+idx[j]*40;
        if(rd32(s+4)!=1) return EK_SECTION;                                       /* SHT_PROGBITS: has file contents (not .bss) */
        uint32_t addr=rd32(s+12), o=rd32(s+16), sz=rd32(s+20);
        if((uint64_t)o+sz>n||vals[j]<addr||(uint64_t)vals[j]+16>(uint64_t)addr+sz) return EK_RANGE;
        off[j]=o+(uint32_t)(vals[j]-addr);
    }
    if(memcmp(d+off[0],d+off[1],16)) return EK_DIFF;
    int same=1; for(int i=1;i<16;i++) if(d[off[0]+i]!=d[off[0]]) same=0;
    if(same) return EK_CONST;
    memcpy(out,d+off[0],16);
    return EK_OK;
}
static int key_from_elf(const char*path,uint8_t out[16]){
    int fd=open(path,O_RDONLY|O_CLOEXEC); if(fd<0) return -1;
    struct stat st; if(fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_size<52||(uint64_t)st.st_size>ELF_MAX){ close(fd); return -1; }
    size_t n=(size_t)st.st_size; uint8_t*d=malloc(n); if(!d){ close(fd); return -1; }
    size_t got=0; while(got<n){ ssize_t r=read(fd,d+got,n-got); if(r<=0) break; got+=(size_t)r; }
    close(fd);
    int rc=got==n?elf_find_key(d,n,out):-1;
    wipe(d,n); free(d);
    return rc;
}
static int key_from_file(const char*path,uint8_t out[16]){
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW); if(fd<0) return -1;
    struct stat st; char b[40]; int rc=-1;
    if(fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&!(st.st_mode&077)&&st.st_size>=32&&st.st_size<=34){
        ssize_t r=read(fd,b,sizeof b-1);
        if(r>=32){
            int n=(int)r; if(n>32&&b[n-1]=='\n') n--; if(n>32&&b[n-1]=='\r') n--;
            if(n==32){
                rc=0;
                for(int i=0;i<16&&!rc;i++){ unsigned v; char h[3]={b[2*i],b[2*i+1],0}; if(!isxdigit((unsigned char)h[0])||!isxdigit((unsigned char)h[1])||sscanf(h,"%2x",&v)!=1) rc=-1; else out[i]=(uint8_t)v; }
            }
        }
        wipe(b,sizeof b);
    }
    close(fd);
    return rc;
}
static void key_init(void){
    uint8_t k[16]; K.src=KS_NONE; K.confirmed=0;
    if(key_from_elf(P(STOCK_EXE),k)==EK_OK) K.src=KS_STOCK;
    else if(key_from_elf(P(VENDOR_EXE),k)==EK_OK) K.src=KS_VENDOR;
    else if(key_from_file(P(KEY_FILE),k)==0) K.src=KS_FILE;
    if(K.src!=KS_NONE){ aes_expand(&K.ek,k); memcpy(K.iv,k,16); }
    wipe(k,sizeof k);
}

/* =====================================================================================================================
 * decode: 320 payload bytes -> event. Error strings are the contract's "err" values. */
enum { DE_OK=0, DE_DECODE, DE_B64, DE_NOKEY, DE_FIELDS };
static const char*const DE_NAME[5]={"ok","decode","b64","nokey","fields"};
static int cs_decode(const uint8_t raw[PAYLOAD_N],CsNorm*out){
    size_t n=0; while(n<PAYLOAD_N&&raw[n]) n++;
    if(!n) return DE_DECODE;
    uint8_t ct[256]; int cn=b64_decode((const char*)raw,n,ct,sizeof ct);
    if(cn<16||cn>240||cn%16) return DE_B64;
    if(K.src==KS_NONE) return DE_NOKEY;
    uint8_t pt[256]; aes_cbc_decrypt(&K.ek,K.iv,ct,(size_t)cn,pt);
    CsRaw r; int pr=cs_parse((const char*)pt,(size_t)cn,&r);
    wipe(pt,sizeof pt); wipe(ct,sizeof ct);
    if(pr==1) return DE_DECODE;
    if(pr==2) return DE_FIELDS;
    cs_normalize(&r,out); wipe(&r,sizeof r);
    K.confirmed=1;
    return DE_OK;
}

/* ---- events: one JSON object per line on stdout ---- */
static void emit(const char*fmt,...){
    char b[2048]; va_list a; va_start(a,fmt); int n=vsnprintf(b,sizeof b-2,fmt,a); va_end(a);
    if(n<0) return; if(n>(int)sizeof b-3) n=(int)sizeof b-3;
    b[n++]='\n';
    if(fwrite(b,1,(size_t)n,stdout)!=(size_t)n||fflush(stdout)!=0) _exit(0);   /* the UI is gone */
}
static void jstr(char*o,size_t cap,const char*s){       /* JSON string body: only " and \ need escaping (no controls remain) */
    size_t n=0; for(;*s&&n+3<cap;s++){ if(*s=='"'||*s=='\\') o[n++]='\\'; o[n++]=*s; } o[n]=0;
}
/* rest=1: the tag was already on the reader at the helper's first poll (resting at start, nfc-plan §5.7), not a tap */
static void emit_cs(const char*uid,uint32_t pid,const CsNorm*c,int rest,const char*ext,int rd){   /* ext: sector 0 (NULL = not read); rd: our roast date, unix day */
    char b[1600], x[40]=""; size_t n=0;
    if(ext) snprintf(x,sizeof x,rd>0?"\"ext\":\"%s\",\"rd\":%d,":"\"ext\":\"%s\",",ext,rd);
    n+=(size_t)snprintf(b+n,sizeof b-n,"{\"ev\":\"tag\",\"kind\":\"cs\",\"uid\":\"%s\",\"pid\":\"%08x\",%s%s\"cs\":{",uid,pid,rest?"\"rest\":1,":"",x);
    int first=1;
    for(int k=0;k<4;k++) if(c->has[k]){ n+=(size_t)snprintf(b+n,sizeof b-n,"%s\"%s\":%ld",first?"":",",FNAME[k],c->num[k]); first=0; }
    for(int k=F_N1;k<NF;k++){ char e[150]; jstr(e,sizeof e,c->t[k]); n+=(size_t)snprintf(b+n,sizeof b-n,"%s\"%s\":\"%s\"",first?"":",",FNAME[k],e); first=0; }
    snprintf(b+n,sizeof b-n,"}}");
    emit("%s",b);
}

/* =====================================================================================================================
 * bus. Register-addressed byte access over /dev/i2c-1 like stock (write [reg,val]; write [reg] then read 1 byte).
 * The fd is opened per session and closed after it, so this process holds nothing while stock runs. */
/* RC522 / FM175xx registers and commands */
enum { R_CMD=0x01, R_COMIEN=0x02, R_COMIRQ=0x04, R_ERR=0x06, R_STATUS2=0x08, R_FIFO=0x09, R_FIFOLVL=0x0A, R_CONTROL=0x0C,
       R_BITFRAME=0x0D, R_COLL=0x0E, R_MODE=0x11, R_TXMODE=0x12, R_RXMODE=0x13, R_TXCTL=0x14, R_TXASK=0x15, R_RXSEL=0x17,
       R_RFCFG=0x26, R_GSN=0x27, R_CWGSP=0x28, R_MODGSP=0x29, R_TMODE=0x2A, R_TPRESC=0x2B, R_TRELH=0x2C, R_TRELL=0x2D,
       R_VERSION=0x37 };
enum { C_IDLE=0x00, C_TRANSCEIVE=0x0C, C_MFAUTH=0x0E, C_SOFTRESET=0x0F };
static int bus_fd=-1, bus_err=0;
#ifdef MERAKIPLUS_NFC_FAKE
#include "merakiplus_nfc_fake.h"
#else
static int bus_open(void){
    bus_err=0;
    bus_fd=open(NFC_I2C_DEV,O_RDWR|O_CLOEXEC); if(bus_fd<0) return 0;
    if(ioctl(bus_fd,NFC_I2C_SLAVE,NFC_I2C_ADDR)<0){ close(bus_fd); bus_fd=-1; return 0; }
    return 1;
}
static void bus_close(void){ if(bus_fd>=0) close(bus_fd); bus_fd=-1; }
static void W(uint8_t reg,uint8_t v){ if(bus_err||bus_fd<0){ bus_err=1; return; } uint8_t b[2]={reg,v}; if(write(bus_fd,b,2)!=2) bus_err=1; }
static uint8_t R(uint8_t reg){
    if(bus_err||bus_fd<0){ bus_err=1; return 0; }
    uint8_t v=0; if(write(bus_fd,&reg,1)!=1||read(bus_fd,&v,1)!=1){ bus_err=1; return 0; }
    return v;
}
#endif

static void setbits(uint8_t r,uint8_t m){ W(r,(uint8_t)(R(r)|m)); }
static void clrbits(uint8_t r,uint8_t m){ W(r,(uint8_t)(R(r)&~m)); }
static void antenna_off(void){ clrbits(R_TXCTL,0x03); }

/* Type A configuration — the register values of stock's PcdConfig('A'), as data (nfc-plan §2.1), incl. the FM175xx
 * extended-register sequence through 0x37, plus a timer for our own transceive timeouts. */
static const uint8_t CFG_A[][2]={ {R_MODE,0x3D},{R_RXSEL,0x86},{R_RFCFG,0x58},{R_TXASK,0x40},{R_TXMODE,0x00},{R_RXMODE,0x00},{R_CONTROL,0x00} };
static const uint8_t CFG_A_EXT[][2]={ {R_VERSION,0x00},{R_VERSION,0x5E},{R_RFCFG,0x68},{R_RXSEL,0x88},{R_MODGSP,0x0F},{0x35,0xED},{0x3B,0xA5},
                                      {R_VERSION,0xAE},{0x3B,0x72},{R_GSN,0x7C},{R_CWGSP,0x1F} };
static void config_a(void){
    antenna_off(); sleep_us(800);
    clrbits(R_STATUS2,0x08); clrbits(R_COMIEN,0x80);
    for(size_t i=0;i<sizeof CFG_A/sizeof CFG_A[0];i++) W(CFG_A[i][0],CFG_A[i][1]);
    uint8_t ver=R(R_VERSION);
    for(size_t i=0;i<sizeof CFG_A_EXT/sizeof CFG_A_EXT[0];i++) W(CFG_A_EXT[i][0],CFG_A_EXT[i][1]);
    W(R_VERSION,ver);
    W(R_TMODE,0x88); W(R_TPRESC,0x00); W(R_TRELH,0x00); W(R_TRELL,0x40);     /* TAuto, ~19 ms */
    setbits(R_TXCTL,0x03); sleep_us(8000);                                     /* antenna on + settle, as stock */
}

enum { PC_TIMEOUT=-2, PC_ERR=-3, PC_BUS=-1 };
/* one command through the chip's FIFO. Transceive: returns the number of bytes received (bits in *rxbits);
 * MFAuthent: returns 0 when the command completed. */
static int pcd_com(uint8_t cmd,const uint8_t*tx,int txn,int txbits,uint8_t*rx,int rxmax,int*rxbits){
    uint8_t irqen=cmd==C_MFAUTH?0x12:0x77, waitfor=cmd==C_MFAUTH?0x10:0x30;
    W(R_COMIEN,(uint8_t)(irqen|0x80)); W(R_COMIRQ,0x7F); W(R_CMD,C_IDLE); W(R_FIFOLVL,0x80);
    for(int i=0;i<txn;i++) W(R_FIFO,tx[i]);
    W(R_BITFRAME,(uint8_t)(txbits&7)); W(R_CMD,cmd);
    if(cmd==C_TRANSCEIVE) W(R_BITFRAME,(uint8_t)(0x80|(txbits&7)));
    uint8_t irq=0; int i;
    for(i=0;i<400;i++){ irq=R(R_COMIRQ); if(bus_err) break; if(irq&waitfor) break; if(irq&0x01) break; }
    W(R_BITFRAME,(uint8_t)(txbits&7));
    int rc;
    if(bus_err) rc=PC_BUS;
    else if(!(irq&waitfor)) rc=PC_TIMEOUT;
    else if(R(R_ERR)&0x1B) rc=PC_ERR;                                         /* BufferOvfl, CollErr, ParityErr, ProtocolErr */
    else if(cmd==C_TRANSCEIVE){
        int n=R(R_FIFOLVL)&0x7F, last=R(R_CONTROL)&0x07;
        if(rxbits) *rxbits=last?(n-1)*8+last:n*8;
        if(n>rxmax) n=rxmax;
        for(int k=0;k<n;k++) rx[k]=R(R_FIFO);
        rc=bus_err?PC_BUS:n;
    } else rc=0;
    W(R_CMD,C_IDLE);
    return bus_err?PC_BUS:rc;
}
static int tx_crc(const uint8_t*f,int n,uint8_t*rx,int rxmax,int*rb){
    uint8_t b[24]; memcpy(b,f,(size_t)n); uint16_t c=crc_a(f,(size_t)n); b[n]=(uint8_t)c; b[n+1]=(uint8_t)(c>>8);
    return pcd_com(C_TRANSCEIVE,b,n+2,0,rx,rxmax,rb);
}
static int rx_crc_ok(const uint8_t*r,int n){ if(n<3) return 0; uint16_t c=crc_a(r,(size_t)n-2); return r[n-2]==(uint8_t)c&&r[n-1]==(uint8_t)(c>>8); }

/* outcome of one session */
enum { S_NOTAG=0, S_RESTING, S_TAG_CS, S_TAG_ERR, S_TAG_OTHER, S_GONE_MID, S_RETRY, S_EBUS, S_ENOBUS, S_EVER, S_PROBED };
typedef struct { uint8_t uid[10]; int uidn; uint8_t sak; int err; uint32_t pid; CsNorm cs; int ext, rd; } TagRes;   /* ext/rd: sector 0, our record */
static struct { int64_t polls, sessions, reads, errs; const char*last; int chip; } D={0,0,0,0,"-",0};

static void uid_hex(const uint8_t*u,int n,char*o){ for(int i=0;i<n;i++) sprintf(o+2*i,"%02X",u[i]); o[2*n]=0; }

/* presence + identity: WUPA, then anticollision/select per cascade level. sel=0: anticollision only (UID).
 * Returns 1 = tag (uid filled; with sel also sak), 0 = no tag, <0 = PC_* error */
static int wupa(void){ uint8_t f=0x52, r[4]; int rb=0; int n=pcd_com(C_TRANSCEIVE,&f,1,7,r,sizeof r,&rb); if(n==PC_TIMEOUT) return 0; if(n<0) return n; return (n==2&&rb==16)?1:PC_ERR; }
static int identify(TagRes*t,int sel){
    t->uidn=0; t->sak=0;
    for(int cl=0;cl<2;cl++){
        uint8_t sc=cl?0x95:0x93, f[9]={sc,0x20}, r[8]; int rb=0;
        clrbits(R_COLL,0x80);
        int n=pcd_com(C_TRANSCEIVE,f,2,0,r,sizeof r,&rb);
        if(n==PC_TIMEOUT) return cl?PC_ERR:0;
        if(n<0) return n;
        if(n!=5||(r[0]^r[1]^r[2]^r[3])!=r[4]) return PC_ERR;
        int casc=r[0]==0x88&&cl==0;
        if(casc){ memcpy(t->uid,r+1,3); t->uidn=3; } else { memcpy(t->uid+t->uidn,r,4); t->uidn+=4; }
        if(!sel&&!casc) return 1;
        f[1]=0x70; memcpy(f+2,r,5);
        n=tx_crc(f,7,r,sizeof r,&rb);
        if(n==PC_TIMEOUT) return PC_ERR;
        if(n<0) return n;
        if(n!=3||!rx_crc_ok(r,3)) return PC_ERR;
        t->sak=r[0];
        if(!(r[0]&0x04)) return (casc?PC_ERR:1);                                /* SAK cascade bit clear: UID complete */
        if(!casc) return PC_ERR;
    }
    return PC_ERR;
}
static void hlta(void){ uint8_t f[2]={0x50,0x00}, r[4]; int rb; tx_crc(f,2,r,sizeof r,&rb); }
static int sak_classic(uint8_t s){ s&=(uint8_t)~0x04; return s==0x08||s==0x18||s==0x88||s==0x09||s==0x01||s==0x28||s==0x38; }
/* MIFARE Classic: one key-A authentication per sector 1..7, READ of the 20 data blocks. 0 ok, else S_* */
static const uint8_t KEY_A_DEFAULT[6]={0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};       /* the public transport key; not the payload key */
static int classic_read(TagRes*t,uint8_t out[PAYLOAD_N],int*err){
    const uint8_t*u4=t->uid+t->uidn-4; int o=0;
    for(int sec=1;sec<=7;sec++){
        uint8_t a[12]={0x60,(uint8_t)(sec*4)}; memcpy(a+2,KEY_A_DEFAULT,6); memcpy(a+8,u4,4);
        int n=pcd_com(C_MFAUTH,a,12,0,NULL,0,NULL);
        if(n==PC_BUS) return S_EBUS;
        if(n<0||!(R(R_STATUS2)&0x08)){ if(bus_err) return S_EBUS; *err=1; return S_TAG_ERR; }   /* auth (or the tag left: caller checks) */
        int nb=sec==7?2:3;
        for(int b=0;b<nb;b++){
            uint8_t f[2]={0x30,(uint8_t)(sec*4+b)}, r[20]; int rb=0;
            n=tx_crc(f,2,r,sizeof r,&rb);
            if(n==PC_TIMEOUT) return S_GONE_MID;
            if(n==PC_BUS) return S_EBUS;
            if(n!=18||!rx_crc_ok(r,18)){ *err=2; return S_RETRY; }               /* NAK (4 bits), short frame or CRC */
            memcpy(out+o,r,16); o+=16;
        }
    }
    return 0;
}
/* Meraki+'s record in block 1 (docs/nfc-plan.md §14), 16 bytes: "MK+" | version 1 | payload CRC-32 (LE) | roast date as days
 * since 2020-01-01 (LE, 0 = none) | 4 reserved (0) | CRC_A of bytes 0..13 (LE). The payload CRC ties the date to the recipe
 * it was saved for: a tag rewritten with another coffee does not keep the old bag's date. */
#define EXT_BLK   1
#define EXT_EPOCH 18262                /* 2020-01-01 as days since 1970-01-01 */
enum { EXT_NONE=0, EXT_BLANK, EXT_OURS, EXT_OTHER };
static const char*const EXT_NAME[4]={"none","blank","ours","other"};
static void ext_make(uint8_t b[16],uint32_t pid,int day){
    memset(b,0,16); b[0]='M'; b[1]='K'; b[2]='+'; b[3]=1;
    for(int i=0;i<4;i++) b[4+i]=(uint8_t)(pid>>(8*i));
    int d=day>EXT_EPOCH&&day-EXT_EPOCH<=0xFFFF?day-EXT_EPOCH:0; b[8]=(uint8_t)d; b[9]=(uint8_t)(d>>8);
    uint16_t c=crc_a(b,14); b[14]=(uint8_t)c; b[15]=(uint8_t)(c>>8);
}
/* our own record (version 1): *day = 0 when it has no date, belongs to another payload, or is damaged or a newer version */
static int ext_ours(const uint8_t b[16],uint32_t pid,int*day){
    *day=0; if(b[0]!='M'||b[1]!='K'||b[2]!='+') return 0;
    uint16_t c=crc_a(b,14);
    if(b[3]==1&&b[14]==(uint8_t)c&&b[15]==(uint8_t)(c>>8)&&rd32(b+4)==pid){ int d=b[8]|b[9]<<8; if(d) *day=d+EXT_EPOCH; }
    return 1;
}
static int blk_read(int blk,uint8_t out[16]){          /* 0 ok, else PC_* */
    uint8_t f[2]={0x30,(uint8_t)blk}, r[20]; int rb=0; int n=tx_crc(f,2,r,sizeof r,&rb);
    if(n<0) return n;
    if(n!=18||!rx_crc_ok(r,18)) return PC_ERR;
    memcpy(out,r,16); return 0;
}
static int sec0_auth(const TagRes*t){
    uint8_t a[12]={0x60,EXT_BLK}; memcpy(a+2,KEY_A_DEFAULT,6); memcpy(a+8,t->uid+t->uidn-4,4);
    return pcd_com(C_MFAUTH,a,12,0,NULL,0,NULL)>=0&&(R(R_STATUS2)&0x08)&&!bus_err;
}
/* what sector 0 holds. Never fails the tap: without access it is EXT_NONE. Leaves sector 0 authenticated when not EXT_NONE. */
static void ext_get(TagRes*t){
    uint8_t b1[16],b2[16]; t->ext=EXT_NONE; t->rd=0;
    if(!sec0_auth(t)||blk_read(EXT_BLK,b1)||blk_read(EXT_BLK+1,b2)) return;
    if(ext_ours(b1,t->pid,&t->rd)){ t->ext=EXT_OURS; return; }
    int z=1; for(int i=0;i<16;i++) if(b1[i]||b2[i]) z=0;
    t->ext=z?EXT_BLANK:EXT_OTHER;
}
static int ack(const uint8_t*f,int n){ uint8_t r[4]={0}; int rb=0; int k=tx_crc(f,n,r,sizeof r,&rb); return k<0?k:(k==1&&rb==4&&(r[0]&0x0F)==0x0A)?1:0; }
/* the only write in this program: rec -> block 1. 1 = read back identical, 0 = refused (write-protected), <0 = PC_* (try again) */
static int ext_put(const uint8_t rec[16]){
    static const uint8_t cmd[2]={0xA0,EXT_BLK}; uint8_t chk[16];
    int k=ack(cmd,2); if(k<=0) return k;
    k=ack(rec,16); if(k==0) return 0;
    if(k==PC_BUS) return k;
    k=blk_read(EXT_BLK,chk); if(k) return k;                                       /* a lost ACK does not matter: the read-back decides */
    return memcmp(chk,rec,16)?PC_ERR:1;
}
/* the pending "roast" command. It waits for its tag; done = an outcome to report after the session */
static struct { int on, tries, done, day; const char*err; uint32_t pid; uint8_t uid[10]; int uidn; } Q;
#define Q_TRIES 4
static int q_match(const TagRes*t){ return Q.on&&!Q.done&&t->uidn==Q.uidn&&!memcmp(t->uid,Q.uid,(size_t)Q.uidn); }
static void q_end(const char*err){ Q.done=1; Q.err=err; }
static void q_run(TagRes*t){                                                        /* tag selected, payload read: t->pid is current, t->ext from ext_get */
    if(t->pid!=Q.pid){ q_end("pid"); return; }
    if(t->ext==EXT_OTHER){ q_end("other"); return; }
    int k=PC_ERR;
    if(t->ext!=EXT_NONE){ uint8_t rec[16]; ext_make(rec,Q.pid,Q.day); k=ext_put(rec); }
    if(k==1){ t->ext=EXT_OURS; t->rd=Q.day; q_end(NULL); return; }
    if(k==0){ q_end("ro"); return; }
    if(++Q.tries>=Q_TRIES) q_end(t->ext==EXT_NONE?"auth":"write");
}
static void session_end(int selected){
    if(selected) hlta();
    clrbits(R_STATUS2,0x08);                                                     /* Crypto1 off */
    antenna_off();
    W(R_CMD,C_IDLE);
}
/* one bus session. probe: reset + version only (no RF). rest: the UID of the tag believed to rest on the reader. */
static int session(int probe,const TagRes*rest,TagRes*t){
    D.sessions++;
    if(!bus_open()) return S_ENOBUS;
    W(R_CMD,C_SOFTRESET); sleep_us(2000);
    for(int i=0;i<25&&!bus_err&&(R(R_CMD)&0x0F);i++) sleep_us(1000);
    uint8_t ver=R(R_VERSION);
    if(bus_err){ bus_close(); return S_ENOBUS; }
    if(!ver){ session_end(0); bus_close(); return S_EVER; }
    D.chip=ver;
    int rc=S_PROBED, sel=0;
    if(!probe){
        config_a(); D.polls++;
        int p=wupa();
        if(p==0) rc=S_NOTAG;
        else if(p<0) rc=p==PC_BUS?S_EBUS:S_RETRY;
        else {
            int id=identify(t,1); sel=id==1;
            if(id==0) rc=S_NOTAG;
            else if(id<0) rc=id==PC_BUS?S_EBUS:S_RETRY;
            else if(rest&&rest->uidn==t->uidn&&!memcmp(rest->uid,t->uid,(size_t)t->uidn)){
                rc=S_RESTING;
                if(q_match(t)&&sak_classic(t->sak)){                                  /* "roast" for the resting tag: re-read, then write */
                    uint8_t raw[PAYLOAD_N]; int err=0;
                    if(classic_read(t,raw,&err)==0){ t->pid=crc32_ieee(raw,PAYLOAD_N); ext_get(t); q_run(t); }
                    else if(++Q.tries>=Q_TRIES) q_end("write");
                    wipe(raw,sizeof raw);
                }
            }
            else {                                                                 /* an arrival: a full read */
                D.reads++;
                if(!sak_classic(t->sak)) rc=S_TAG_OTHER;
                else {
                    uint8_t raw[PAYLOAD_N]; int err=0;
                    int r=classic_read(t,raw,&err);
                    if(r==S_TAG_ERR){                                                /* auth failed: wrong key A, or the tag left? */
                        clrbits(R_STATUS2,0x08); sel=0;
                        int still=wupa();
                        rc=still==1?S_RETRY:(still==0?S_GONE_MID:S_EBUS); t->err=1;
                    } else if(r){ rc=r; if(r==S_RETRY) t->err=2; }
                    else {
                        t->pid=crc32_ieee(raw,PAYLOAD_N);
                        int de=cs_decode(raw,&t->cs);
                        if(de==DE_OK){ rc=S_TAG_CS; ext_get(t); if(q_match(t)) q_run(t); } else { rc=S_TAG_ERR; t->err=10+de; }
                    }
                    wipe(raw,sizeof raw);
                }
            }
        }
    }
    session_end(sel);
    if(bus_err) rc=S_EBUS;
    bus_close();
    return rc;
}

/* =====================================================================================================================
 * exclusivity guard (C1): a stock UI process (exe /customer/demo_v9, also "(deleted)") that is NOT stopped -> busy.
 * The same rule as the UI's proc_scan (src/merakiplus.c). Meraki+'s own processes (the launcher and the UI, both named
 * demo_v9) have other executables and never count. */
static int stock_running(void){
    DIR*d=opendir(P("/proc")); if(!d) return 0;
    struct dirent*de; int run=0, self=(int)getpid();
    while((de=readdir(d))&&!run){
        if(de->d_name[0]<'1'||de->d_name[0]>'9') continue;
        int pid=atoi(de->d_name); if(pid<=0||pid==self) continue;
        char p[600],l[256]; snprintf(p,sizeof p,"%s/%d/exe",P("/proc"),pid);
        ssize_t r=readlink(p,l,sizeof l-1); if(r<=0) continue; l[r]=0;
        size_t al=strlen(STOCK_EXE);
        if(strncmp(l,STOCK_EXE,al)||(l[al]!=0&&l[al]!=' ')) continue;
        snprintf(p,sizeof p,"%s/%d/stat",P("/proc"),pid);
        int fd=open(p,O_RDONLY|O_CLOEXEC); if(fd<0) continue;
        char b[600]; ssize_t n=read(fd,b,sizeof b-1); close(fd); if(n<=0) continue; b[n]=0;
        char*q=strrchr(b,')'); if(!q) continue; q++; while(*q==' ') q++;
        if(*q!='T'&&*q!='t') run=1;
    }
    closedir(d);
    return run;
}
static int gpio0_on(void){
    int fd=open(P(GPIO0_VALUE),O_RDONLY|O_CLOEXEC); if(fd<0) return 0;
    char c=0; ssize_t n=read(fd,&c,1); close(fd); return n==1&&c=='1';
}

/* =====================================================================================================================
 * daemon */
enum { ST_UNKNOWN=0, ST_READY, ST_ABSENT, ST_BUSY };
static struct { int state; const char*why; int poll; int fails; int have; TagRes cur; int empty; int64_t next; int polled; } G;   /* polled: a poll has completed */
static volatile sig_atomic_t g_quit=0;
static void on_sig(int s){ (void)s; g_quit=1; }
static void set_state(int st,const char*why){
    if(st==G.state&&(st!=ST_ABSENT||!strcmp(why,G.why))) return;
    G.state=st; G.why=why;
    if(st==ST_READY){ char c[8]; snprintf(c,sizeof c,"0x%02X",D.chip); emit("{\"ev\":\"ready\",\"chip\":\"%s\",\"key\":\"%s\"}",c,KS_NAME[K.src]); }
    else if(st==ST_ABSENT) emit("{\"ev\":\"absent\",\"why\":\"%s\"}",why);
    else if(st==ST_BUSY) emit("{\"ev\":\"busy\",\"why\":\"stock\"}");
}
static const char* tag_err_name(int e){ return e==1?"auth":e==2?"read":(e>=10&&e<15)?DE_NAME[e-10]:"read"; }
static void tick(int probe){
    if(stock_running()){ set_state(ST_BUSY,"stock"); return; }
    if(!gpio0_on()){ set_state(ST_ABSENT,"gpio0"); return; }
    TagRes t; int rc=S_RETRY;
    for(int attempt=0;attempt<2;attempt++){
        memset(&t,0,sizeof t);
        rc=session(probe,G.have?&G.cur:NULL,&t);
        if(rc!=S_RETRY&&rc!=S_EBUS) break;
        if(g_quit) break;
    }
    if(rc==S_ENOBUS){ D.errs++; D.last="i2c"; set_state(ST_ABSENT,"bus"); return; }
    if(rc==S_EVER){ set_state(ST_ABSENT,"ver"); return; }
    if(rc==S_EBUS){ D.errs++; D.last="i2c"; if(++G.fails>=FAILS_ABSENT) set_state(ST_ABSENT,"bus"); return; }
    G.fails=0;
    if(rc==S_RETRY&&t.uidn){ rc=S_TAG_ERR; if(!t.err) t.err=2; }                 /* the same failure twice: report it */
    else if(rc==S_RETRY){ D.errs++; D.last="read"; set_state(ST_READY,""); return; }
    set_state(ST_READY,"");
    if(probe) return;
    char u[24]; uid_hex(t.uid,t.uidn,u);
    int rest=!G.polled; G.polled=1;                                              /* a tag found by the very first poll rested there at start */
    switch(rc){
    case S_NOTAG: if(++G.empty>=2&&G.have){ G.have=0; emit("{\"ev\":\"gone\"}"); } break;
    case S_RESTING: G.empty=0; break;
    case S_GONE_MID: G.empty=0; G.have=0; break;                                 /* pulled away mid-read: no event, a later tap is an arrival */
    case S_TAG_CS: emit_cs(u,t.pid,&t.cs,rest,EXT_NAME[t.ext],t.rd); D.last="ok"; G.have=1; G.cur=t; G.empty=0; break;
    case S_TAG_ERR: D.last=tag_err_name(t.err); D.errs++; emit("{\"ev\":\"tag\",\"kind\":\"classic\",\"uid\":\"%s\",\"err\":\"%s\"}",u,D.last); G.have=1; G.cur=t; G.empty=0; break;
    case S_TAG_OTHER: D.last="other"; emit("{\"ev\":\"tag\",\"kind\":\"other\",\"uid\":\"%s\",\"sak\":\"%02X\"}",u,t.sak); G.have=1; G.cur=t; G.empty=0; break;
    default: break;
    }
    if(Q.on&&Q.done){
        if(Q.err) emit("{\"ev\":\"wr\",\"ok\":0,\"err\":\"%s\"}",Q.err); else emit("{\"ev\":\"wr\",\"ok\":1,\"rd\":%d}",Q.day);
        memset(&Q,0,sizeof Q);
    }
    wipe(&t,sizeof t);
}
/* "roast <UID hex> <payload id> <unix day>": write the roast date (0 = none) to that tag, now or at its next arrival.
 * "roast off": forget it. A malformed command changes nothing. */
static void roast_cmd(const char*a){
    if(!strcmp(a,"off")){ memset(&Q,0,sizeof Q); return; }
    char u[21],p[9]; int day=-1,end=0;
    if(sscanf(a,"%20[0-9A-F] %8[0-9a-f] %d%n",u,p,&day,&end)!=3||a[end]||strlen(p)!=8||(strlen(u)!=8&&strlen(u)!=14)||day<0||(day&&day<=EXT_EPOCH)||day>EXT_EPOCH+0xFFFF) return;
    memset(&Q,0,sizeof Q); Q.uidn=(int)strlen(u)/2; Q.day=day; Q.pid=(uint32_t)strtoul(p,NULL,16);
    for(int i=0;i<Q.uidn;i++){ char h[3]={u[2*i],u[2*i+1],0}; Q.uid[i]=(uint8_t)strtoul(h,NULL,16); }
    Q.on=1;
}
#ifdef MERAKIPLUS_NFC_FAKE
/* TEST build only: transceive arbitrary bytes (hex) to the chip model, so tests/test_nfc.py can show that the model
 * aborts on a write-class command. The shipped helper has no such path. */
static void fake_raw(const char*hex){
    uint8_t f[32]; int n=0; while(n<32&&isxdigit((unsigned char)hex[0])&&isxdigit((unsigned char)hex[1])){ unsigned v; sscanf(hex,"%2x",&v); f[n++]=(uint8_t)v; hex+=2; while(*hex==' ') hex++; }
    if(!bus_open()) return;
    W(R_CMD,C_SOFTRESET); config_a(); uint8_t r[32]; int rb; pcd_com(C_TRANSCEIVE,f,n,0,r,sizeof r,&rb); session_end(0); bus_close();
}
#endif
static void emit_diag(void){
    char c[8]; if(D.chip) snprintf(c,sizeof c,"0x%02X",D.chip); else snprintf(c,sizeof c,"-");
    emit("{\"ev\":\"diag\",\"chip\":\"%s\",\"key\":\"%s\",\"keyst\":\"%s\",\"guard\":\"%s\",\"polls\":%lld,\"sessions\":%lld,\"reads\":%lld,\"errs\":%lld,\"last\":\"%s\"}",
         c,KS_NAME[K.src],K.src==KS_NONE?"none":(K.confirmed?"confirmed":"found"),stock_running()?"stock":"free",
         (long long)D.polls,(long long)D.sessions,(long long)D.reads,(long long)D.errs,D.last);
}
static int tick_ms(void){
#ifdef MERAKIPLUS_NFC_FAKE
    const char*e=getenv("MERAKIPLUS_NFC_TICK_MS"); if(e&&atoi(e)>0) return atoi(e);
#endif
    return POLL_MS;
}
static int daemon_main(void){
    signal(SIGPIPE,SIG_IGN);
    struct sigaction sa; memset(&sa,0,sizeof sa); sa.sa_handler=on_sig; sigaction(SIGTERM,&sa,NULL); sigaction(SIGINT,&sa,NULL);
    memset(&G,0,sizeof G); G.why="";
    key_init();
    tick(1);                                                                     /* probe: ready / absent / busy (no RF) */
    char lb[256]; size_t ln=0;
    while(!g_quit){
        int64_t now=now_ms(); int to=-1;
        if(G.poll){ if(!G.next) G.next=now; to=(int)(G.next-now); if(to<0) to=0; }
        struct pollfd pf={0,POLLIN,0};
        int pr=poll(&pf,1,to);
        if(g_quit) break;
        if(pr>0){
            ssize_t n=read(0,lb+ln,sizeof lb-1-ln);
            if(n<=0) break;                                                      /* EOF: the UI is gone */
            ln+=(size_t)n; lb[ln]=0;
            char*nl;
            while((nl=memchr(lb,'\n',ln))){
                *nl=0; char*c=lb; size_t cl=strlen(c); while(cl&&(c[cl-1]=='\r'||c[cl-1]==' ')) c[--cl]=0;
                if(!strcmp(c,"poll on")){ if(!G.poll){ G.poll=1; G.next=now_ms(); } }
                else if(!strcmp(c,"poll off")) G.poll=0;
                else if(!strncmp(c,"roast ",6)) roast_cmd(c+6);
                else if(!strcmp(c,"diag")) emit_diag();
                else if(!strcmp(c,"quit")) g_quit=1;
#ifdef MERAKIPLUS_NFC_FAKE
                else if(!strncmp(c,"fake-raw ",9)) fake_raw(c+9);                 /* TEST build only: proves the model's write trap */
#endif
                size_t used=(size_t)(nl-lb)+1; memmove(lb,nl+1,ln-used); ln-=used; lb[ln]=0;
            }
            if(ln>=sizeof lb-1) ln=0;                                            /* an over-long line: drop it */
            continue;
        }
        if(G.poll&&now_ms()>=G.next){
            tick(0);
            G.next=now_ms()+(G.state==ST_ABSENT?REPROBE_MS:tick_ms());
        }
    }
    wipe(&K,sizeof K);
    return 0;
}

/* =====================================================================================================================
 * keycheck / decode */
static int load_payload(const char*path,uint8_t out[PAYLOAD_N]){
    FILE*f=fopen(path,"rb"); if(!f) return 0;
    static uint8_t b[65536]; size_t n=fread(b,1,sizeof b-1,f); fclose(f); b[n]=0;
    uint8_t blk[64][16]; memset(blk,0,sizeof blk);
    if(n>8&&!memcmp(b,"+Sector:",8)){                                            /* MIFARE Classic Tool .mct */
        int sec=-1,line=0; char*s=(char*)b;
        for(char*l=strtok(s,"\r\n");l;l=strtok(NULL,"\r\n")){
            if(!strncmp(l,"+Sector:",8)){ sec=atoi(l+8); line=0; continue; }
            if(sec<0||sec>15||line>3||strlen(l)<32) return 0;
            for(int i=0;i<16;i++){ char h[3]={l[2*i],l[2*i+1],0}; unsigned v=0; if(h[0]=='-') v=0; else if(sscanf(h,"%2x",&v)!=1) return 0; blk[sec*4+line][i]=(uint8_t)v; }
            line++;
        }
    } else if(n==1024) memcpy(blk,b,1024);
    else if(n==PAYLOAD_N){ memcpy(out,b,PAYLOAD_N); return 1; }
    else return 0;
    int o=0; for(int bl=4;bl<=29;bl++){ if(bl%4==3) continue; memcpy(out+o,blk[bl],16); o+=16; }
    return 1;
}
static int decode_main(const char*path){
    key_init();
    uint8_t raw[PAYLOAD_N]; if(!load_payload(path,raw)){ fprintf(stderr,"merakiplus_nfc: cannot read %s as a tag dump\n",path); return 2; }
    CsNorm c; int de=cs_decode(raw,&c); uint32_t pid=crc32_ieee(raw,PAYLOAD_N);
    if(de==DE_OK) emit_cs("00000000",pid,&c,0,NULL,0);
    else emit("{\"ev\":\"tag\",\"kind\":\"classic\",\"uid\":\"00000000\",\"err\":\"%s\"}",DE_NAME[de]);
    wipe(&K,sizeof K);
    return 0;
}

/* =====================================================================================================================
 * --selftest */
static int st_n, st_ok;
static void ck(const char*what,int ok){ st_n++; if(ok) st_ok++; else printf("FAIL %s\n",what); }
static void hexb(const char*h,uint8_t*o){ for(size_t i=0;i<strlen(h)/2;i++){ unsigned v; sscanf(h+2*i,"%2x",&v); o[i]=(uint8_t)v; } }
/* a synthetic stock-like ELF in memory (the variations are the negative cases of nfc-plan §9.1) */
enum { X_NONE=0, X_NOSYMTAB, X_KEYSIZE, X_NOTADJ, X_DIFF, X_CONST, X_BSS, X_PASTEND, X_NOFUNC, X_MACHINE, X_SECTS, X_NOTOBJ };
static size_t mk_elf(uint8_t*b,size_t cap,const uint8_t key[16],int x){
    memset(b,0,cap);
    const char shs[]="\0.text\0.data\0.bss\0.symtab\0.strtab\0.shstrtab";
    const char strs[]="\0key\0iv\0decrypt_aes\0app_nfc_thread";
    size_t text=52, data=text+16, symo=data+64, nsym=5, stro=symo+nsym*16, shso=stro+sizeof strs, sho=(shso+sizeof shs+3)&~(size_t)3;
    size_t end=sho+7*40; if(end>cap) return 0;
    memcpy(b,"\177ELF\1\1\1",7); b[16]=2; b[18]=x==X_MACHINE?3:40; b[20]=1;
    #define P32(o,v) do{ uint32_t _v=(uint32_t)(v); b[(o)]=(uint8_t)_v; b[(o)+1]=(uint8_t)(_v>>8); b[(o)+2]=(uint8_t)(_v>>16); b[(o)+3]=(uint8_t)(_v>>24); }while(0)
    #define P16(o,v) do{ b[(o)]=(uint8_t)(v); b[(o)+1]=(uint8_t)((v)>>8); }while(0)
    P32(32,sho); P16(40,52); P16(46,40); P16(48,x==X_SECTS?2000:7); P16(50,6);
    memcpy(b+data+8,key,16);
    memcpy(b+data+24,key,16);
    if(x==X_DIFF) b[data+24+5]^=1;
    if(x==X_CONST){ memset(b+data+8,0x41,16); memset(b+data+24,0x41,16); }
    uint32_t da=0x1000;
    struct { uint32_t nm,val,sz; uint8_t info; uint16_t ndx; } sy[5]={
        {1,da+8,(uint32_t)(x==X_KEYSIZE?32:16),(uint8_t)(x==X_NOTOBJ?0x12:0x11),(uint16_t)(x==X_BSS?3:2)},
        {5,da+(x==X_NOTADJ?40u:24u),16,0x11,2},
        {8,0x100,32,0x12,1},{20,0x120,32,(uint8_t)(x==X_NOFUNC?0x11:0x12),1},{0,0,0,0,0} };
    for(size_t i=0;i<nsym;i++){ size_t o=symo+i*16; P32(o,sy[i].nm); P32(o+4,sy[i].val); P32(o+8,sy[i].sz); b[o+12]=sy[i].info; P16(o+14,sy[i].ndx); }
    memcpy(b+stro,strs,sizeof strs); memcpy(b+shso,shs,sizeof shs);
    /* sections: 0 null, 1 .text, 2 .data, 3 .bss, 4 .symtab, 5 .strtab, 6 .shstrtab */
    uint32_t S[7][10]={{0},{1,1,6,0x100,(uint32_t)text,16,0,0,4,0},{7,1,3,da,(uint32_t)data,64,0,0,4,0},{13,8,3,da,(uint32_t)data,64,0,0,4,0},
        {18,2,0,0,(uint32_t)symo,(uint32_t)(nsym*16),5,1,4,16},{26,3,0,0,(uint32_t)stro,(uint32_t)sizeof strs,0,0,1,0},{34,3,0,0,(uint32_t)shso,(uint32_t)sizeof shs,0,0,1,0}};
    if(x==X_NOSYMTAB) S[4][1]=3;
    if(x==X_PASTEND) S[2][5]=0x100000;
    for(int i=0;i<7;i++) for(int j=0;j<10;j++) P32(sho+(size_t)i*40+(size_t)j*4,S[i][j]);
    #undef P32
    #undef P16
    return end;
}
static int selftest(void){
    uint8_t k[16],p[64],c[64],o[64]; AesKey ek;
    /* BEGIN PUBLIC TEST VECTORS (FIPS-197 appendices B and C.1, SP 800-38A F.2.2, RFC 4648 §10) */
    hexb("000102030405060708090a0b0c0d0e0f",k); hexb("69c4e0d86a7b0430d8cdb78070b4c55a",c); hexb("00112233445566778899aabbccddeeff",p);
    aes_expand(&ek,k); aes_decrypt_block(&ek,c,o); ck("FIPS-197 C.1",!memcmp(o,p,16));
    hexb("2b7e151628aed2a6abf7158809cf4f3c",k); hexb("3925841d02dc09fbdc118597196a0b32",c); hexb("3243f6a8885a308d313198a2e0370734",p);
    aes_expand(&ek,k); aes_decrypt_block(&ek,c,o); ck("FIPS-197 B",!memcmp(o,p,16));
    { uint8_t iv[16]; hexb("000102030405060708090a0b0c0d0e0f",iv);
      hexb("7649abac8119b246cee98e9b12e9197d5086cb9b507219ee95db113a917678b273bed6b8e3c1743b7116e69e222295163ff1caa1681fac09120eca307586e1a7",c);
      hexb("6bc1bee22e409f96e93d7e117393172aae2d8a571e03ac9c9eb76fac45af8e5130c81c46a35ce411e5fbc1191a0a52eff69f2445df4f9b17ad2b417be66c3710",p);
      aes_cbc_decrypt(&ek,iv,c,64,o); ck("SP 800-38A CBC-AES128 decrypt",!memcmp(o,p,64)); }
    { static const char*const V[][2]={{"",""},{"Zg==","f"},{"Zm8=","fo"},{"Zm9v","foo"},{"Zm9vYg==","foob"},{"Zm9vYmE=","fooba"},{"Zm9vYmFy","foobar"}};
      for(int i=1;i<7;i++){ uint8_t d[16]; int n=b64_decode(V[i][0],strlen(V[i][0]),d,sizeof d); ck("RFC 4648 vector",n==(int)strlen(V[i][1])&&!memcmp(d,V[i][1],(size_t)n)); } }
    static const uint8_t TEST_KEY[16]={'M','E','R','A','K','I','P','L','U','S','-','T','E','S','T','!'};   /* the published TEST key */
    /* END PUBLIC TEST VECTORS */
    { uint8_t d[16]; const char*bad[]={"Zg=","Zg===","Z===","Zh==","Zm9=","Zm9v!A==","Zg==Zg==","",NULL};
      for(int i=0;bad[i];i++) ck("base64 rejects a malformed input",b64_decode(bad[i],strlen(bad[i]),d,sizeof d)<0); }
    { uint8_t z[2]={0,0}; ck("CRC_A of 00 00 = A0 1E",crc_a(z,2)==0x1EA0); ck("CRC-32 check value",crc32_ieee((const uint8_t*)"123456789",9)==0xCBF43926u); }
    /* JSON + normalization */
    { const char*ex="{\"gs\":12,\"pw\":18,\"bt\":93,\"bw\":36,\"n1\":\"Example Coffee\",\"n2\":\"Example Roaster\",\"el\":\"1200\",\"pr\":\"3\",\"ct\":\"1\",\"rl\":\"3\",\"bgn\":\"1.1.1\",\"o1\":\"Colombia\",\"o2\":\"\",\"o3\":\"\",\"f1\":\"Cocoa\",\"f2\":\"\",\"f3\":\"\"}";
      CsRaw r; CsNorm n; ck("reference example parses",cs_parse(ex,strlen(ex),&r)==0); cs_normalize(&r,&n);
      ck("reference example values",n.has[F_GS]&&n.num[F_GS]==12&&n.num[F_PW]==180&&n.num[F_BT]==93&&n.num[F_BW]==36&&!strcmp(n.t[F_N1],"Example Coffee")&&!strcmp(n.t[F_EL],"1200")&&!strcmp(n.t[F_BGN],"1.1.1"));
      char t[512]; snprintf(t,sizeof t,"%s trailing garbage \x01\x02",ex); ck("trailing data after the object is ignored",cs_parse(t,strlen(t),&r)==0);
      ck("missing closing brace -> decode",cs_parse(ex,strlen(ex)-1,&r)==1);
      ck("empty object -> fields",cs_parse("{}",2,&r)==2);
      ck("nested value -> decode",cs_parse("{\"o1\":{\"a\":1}}",14,&r)==1);
      ck("array value -> decode",cs_parse("{\"o1\":[1]}",10,&r)==1);
      ck("not an object -> decode",cs_parse("[1]",3,&r)==1); }
    { struct { const char*num; int fld; long want; int has; } N[]={
        {"0.9",F_PW,9,1},{"1.0",F_PW,10,1},{"30.9",F_PW,309,1},{"31.0",F_PW,310,1},{"18.85",F_PW,188,1},{"1.88e1",F_PW,188,1},{"1880e-2",F_PW,188,1},
        {"89",F_BT,89,1},{"90",F_BT,90,1},{"101.9",F_BT,101,1},{"102",F_BT,102,1},{"9",F_BW,9,1},{"10",F_BW,10,1},{"99.99",F_BW,99,1},{"100",F_BW,100,1},
        {"0",F_GS,0,1},{"40",F_GS,40,1},{"41",F_GS,41,1},{"100",F_GS,100,1},{"101",F_GS,101,1},{"-1",F_GS,0,0},{"-0",F_GS,0,1},{"\"12\"",F_GS,0,0},{"null",F_GS,0,0},{"true",F_PW,0,0},{"3.6e1",F_BW,36,1} };
      for(size_t i=0;i<sizeof N/sizeof N[0];i++){
          char j[600]; int n=snprintf(j,sizeof j,"{");
          for(int f=0;f<NF;f++){ if(f==N[i].fld) n+=snprintf(j+n,sizeof j-(size_t)n,"%s\"%s\":%s",f?",":"",FNAME[f],N[i].num); else n+=snprintf(j+n,sizeof j-(size_t)n,"%s\"%s\":%s",f?",":"",FNAME[f],f<4?"1":"\"\""); }
          snprintf(j+n,sizeof j-(size_t)n,"}");
          CsRaw r; CsNorm m; int pr=cs_parse(j,strlen(j),&r); cs_normalize(&r,&m);
          char w[80]; snprintf(w,sizeof w,"normalize %s=%s",FNAME[N[i].fld],N[i].num);
          ck(w,pr==0&&m.has[N[i].fld]==N[i].has&&(!N[i].has||m.num[N[i].fld]==N[i].want));
      } }
    { struct { int fld; const char*in,*want; } T[]={
        {F_N1,"\"00\"",""},{F_N1,"\"\"",""},{F_N1,"5",""},{F_N1,"\"  Cocoa\\t\\tnotes \\u0001 \"","Cocoa notes"},{F_N1,"\"Caf\\u00e9 \\ud83d\\ude00\"","Caf\xc3\xa9 \xf0\x9f\x98\x80"},
        {F_N1,"\"a\\\"b\\\\c\"","a\"b\\c"},{F_N1,"\"\xff\xfe\"",""},{F_N1,"\"\xc0\xaf\"",""},
        {F_N1,"\"QQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQ\"","QQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQ"},
        {F_N1,"\"QQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQ\xc3\xa9\"","QQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQQ"},
        {F_EL,"\"1200\"","1200"},{F_EL,"\"01200\"","1200"},{F_EL,"\"12a0\"",""},{F_EL,"\"10000\"",""},{F_EL,"\"0\"","0"},
        {F_PR,"\"00\"",""},{F_PR,"\"1\"","1"},{F_PR,"\"7\"","7"},{F_PR,"\"8\"",""},{F_RL,"\"0\"",""},{F_RL,"\"3\"","3"},{F_CT,"\"0\"","0"},{F_CT,"\"1\"","1"},{F_CT,"\"2\"",""},
        {F_BGN,"\"1.1\"","1.1"},{F_BGN,"\"1.1.1\"","1.1.1"},{F_BGN,"\"12.34.56\"","12.34.56"},{F_BGN,"\"1\"",""},{F_BGN,"\"1.1.1.1\"",""},{F_BGN,"\"123.1\"",""},
        {F_BGN,"\"../1.1\"",""},{F_BGN,"\"a.b\"",""},{F_BGN,"\"1..1\"",""},{F_BGN,"\"1.1/\"",""} };
      for(size_t i=0;i<sizeof T/sizeof T[0];i++){
          char j[700]; int n=snprintf(j,sizeof j,"{");
          for(int f=0;f<NF;f++){ if(f==T[i].fld) n+=snprintf(j+n,sizeof j-(size_t)n,"%s\"%s\":%s",f?",":"",FNAME[f],T[i].in); else n+=snprintf(j+n,sizeof j-(size_t)n,"%s\"%s\":%s",f?",":"",FNAME[f],f<4?"1":"\"\""); }
          snprintf(j+n,sizeof j-(size_t)n,"}");
          CsRaw r; CsNorm m; int pr=cs_parse(j,strlen(j),&r); cs_normalize(&r,&m);
          char w[120]; snprintf(w,sizeof w,"text %s=%.40s",FNAME[T[i].fld],T[i].in);
          ck(w,pr==0&&!strcmp(m.t[T[i].fld],T[i].want));
      } }
    /* ELF key provider: the positive case and every negative of §9.1 */
    { static uint8_t e[4096]; uint8_t got[16]; size_t n=mk_elf(e,sizeof e,TEST_KEY,X_NONE);
      ck("ELF: key found by symbol name",elf_find_key(e,n,got)==EK_OK&&!memcmp(got,TEST_KEY,16));
      struct { int x, want; const char*w; } X[]={{X_NOSYMTAB,EK_NOSYMTAB,"no symbol table"},{X_KEYSIZE,EK_SIZE,"wrong symbol size"},{X_NOTADJ,EK_ADJ,"iv not adjacent"},
        {X_DIFF,EK_DIFF,"key != iv"},{X_CONST,EK_CONST,"constant bytes"},{X_BSS,EK_SECTION,"symbol in .bss"},{X_PASTEND,EK_RANGE,"section past the end"},
        {X_NOFUNC,EK_NOFUNC,"missing NFC function symbol"},{X_MACHINE,EK_HDR,"not ARM"},{X_SECTS,EK_SECT,"absurd section count"},{X_NOTOBJ,EK_NOKEY,"key is not a data object"}};
      for(size_t i=0;i<sizeof X/sizeof X[0];i++){ n=mk_elf(e,sizeof e,TEST_KEY,X[i].x); char w[80]; snprintf(w,sizeof w,"ELF negative: %s",X[i].w); ck(w,elf_find_key(e,n,got)==X[i].want); }
      n=mk_elf(e,sizeof e,TEST_KEY,X_NONE);
      int trunc_ok=1; for(size_t cut=0;cut<n;cut+=7) if(elf_find_key(e,cut,got)==EK_OK) trunc_ok=0;
      ck("ELF: every truncation fails closed",trunc_ok);
      uint32_t seed=12345; int fuzz_ok=1;
      for(int it=0;it<20000;it++){
          static uint8_t f[4096]; memcpy(f,e,n);
          for(int m=0;m<1+it%4;m++){ seed=seed*1103515245u+12345u; f[(seed>>8)%n]^=(uint8_t)(1u<<((seed>>4)&7)); }
          if(elf_find_key(f,n,got)==EK_OK&&memcmp(got,TEST_KEY,16)){                 /* a key that is not the one in the file */
              int same=1; for(int i=1;i<16;i++) if(got[i]!=got[0]) same=0;
              if(same) fuzz_ok=0;
          }
      }
      ck("ELF: mutation fuzz never yields a constant key or crashes",fuzz_ok);
      wipe(got,sizeof got); }
    printf("%d/%d ok\n",st_ok,st_n);
    return st_ok==st_n?0:1;
}

int main(int argc,char**argv){
    aes_init();
#ifdef __linux__
    prctl(PR_SET_DUMPABLE,0,0,0,0);
#endif
    struct rlimit rl={0,0}; setrlimit(RLIMIT_CORE,&rl);
    if(argc==2&&!strcmp(argv[1],"--selftest")) return selftest();
    if(argc==2&&!strcmp(argv[1],"keycheck")){ key_init(); printf("{\"ev\":\"key\",\"key\":\"%s\"}\n",KS_NAME[K.src]); int rc=K.src==KS_NONE; wipe(&K,sizeof K); return rc; }
    if(argc==3&&!strcmp(argv[1],"decode")) return decode_main(argv[2]);
    if(argc!=1){ fprintf(stderr,"usage: merakiplus_nfc [keycheck | decode <file> | --selftest]\n"); return 2; }
    return daemon_main();
}
