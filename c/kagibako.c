/* 鍵箱 C版 (HTML版と同じ形式)
 * build: cc -O2 kagibako.c -lsodium -o kagibako
 * 使い方: kagibako e|d 入力 出力 [鍵ファイル]   (パスワードは対話入力、文字はUTF-8/NFC)
 * 要 libsodium と AES 対応CPU。出力先が既にある場合は上書きしない。 */
#include <sodium.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif
#define MAX (20UL*1024*1024)

static void die(const char *m){ fprintf(stderr,"%s\n",m); exit(1); }

static void readpw(const char *q,char *p,size_t cap){
    size_t n=0; int c;
    fputs(q,stderr);
#ifdef _WIN32
    /* Windows のコンソール入力は ASCII のみ対応 */
    while((c=_getch())!='\r'){
        if(c=='\b'){ if(n) n--; }
        else if(c>126||c<32) die("Windows版のパスワードは半角英数記号のみです");
        else if(n+1<cap) p[n++]=(char)c;
    }
#else
    struct termios old,t; int tty=!tcgetattr(0,&old);
    if(tty){ t=old; t.c_lflag&=~ECHO; tcsetattr(0,TCSAFLUSH,&t); }
    while((c=getchar())!=EOF&&c!='\n') if(n+1<cap) p[n++]=(char)c;
    if(tty) tcsetattr(0,TCSAFLUSH,&old);
#endif
    p[n]=0; fputc('\n',stderr);
}

/* 第1層: 鍵付きの加算とビット回転 */
static void calc(unsigned char *u,size_t n,const unsigned char *key,int dec){
    static const unsigned char nonce[12];
    unsigned char *ks=malloc(n*2); if(!ks) die("メモリ不足");
    crypto_stream_chacha20_ietf(ks,n*2,nonce,key);
    for(size_t i=0;i<n;i++){
        unsigned a=ks[2*i],r=ks[2*i+1]&7,x=u[i];
        if(dec) u[i]=(unsigned char)(((x>>r)|(x<<(8-r)))-a);
        else { x=(x+a)&255; u[i]=(unsigned char)((x<<r)|(x>>(8-r))); }
    }
    free(ks);
}

int main(int argc,char **argv){
    if(argc<4||argc>5||(strcmp(argv[1],"e")&&strcmp(argv[1],"d"))) die("usage: kagibako e|d in out [keyfile]");
    int enc=argv[1][0]=='e';
    if(sodium_init()<0||!crypto_aead_aes256gcm_is_available()) die("AES-256-GCM が使えません");
    FILE *f=fopen(argv[2],"rb"); if(!f) die("入力を開けません");
    size_t cap=65536,n=0,r; unsigned char *in=malloc(cap);
    while(in&&(r=fread(in+n,1,cap-n,f))>0){
        n+=r; if(n>MAX*10+1000000) die("大きすぎます");
        if(n==cap) in=realloc(in,cap*=2);
    }
    if(!in||ferror(f)) die("読み込み失敗"); fclose(f);
    if(enc&&n>MAX) die("大きすぎます(20MBまで)");
    if(!enc&&!(n>=4&&!memcmp(in,"KGB2",4))){ /* 16進数(または前の版の0と1)をバイト列へ戻す */
        size_t m=0;
        for(size_t i=0;i<n;i++){
            unsigned char x=in[i];
            if(!(x==' '||x=='\n'||x=='\r'||x=='\t'||x==0xef||x==0xbb||x==0xbf)) in[m++]=x;
        }
        int hex=m>=8&&!memcmp(in,"4B474232",8), step=hex?4:1; /* 1文字あたりのビット数 */
        unsigned v=0; int bits=0; size_t k=0;
        for(size_t i=0;i<m;i++){
            int x=in[i],d=-1;
            if(x>='0'&&x<='9') d=x-'0';
            else if((x|32)>='a'&&(x|32)<='f') d=(x|32)-'a'+10;
            if(d<0||(!hex&&d>1)) die("暗号文に使えない文字があります");
            v=(v<<step)|d; bits+=step;
            if(bits==8){ in[k++]=(unsigned char)v; v=0; bits=0; }
        }
        if(bits) die("文字が欠けています");
        n=k;
    }

    static char pw[1024],pw2[1024];
    readpw("パスワード: ",pw,sizeof pw);
    if(enc){
        readpw("もう一度: ",pw2,sizeof pw2);
        if(strcmp(pw,pw2)||strlen(pw)<12) die("不一致、または12文字未満です");
    }
    static unsigned char secret[1024+33],key[96];
    size_t pl=strlen(pw); memcpy(secret,pw,pl);
    if(argc==5){
        FILE *kf=fopen(argv[4],"rb"); if(!kf) die("鍵ファイルを開けません");
        crypto_hash_sha256_state st; crypto_hash_sha256_init(&st);
        unsigned char buf[4096];
        while((r=fread(buf,1,sizeof buf,kf))>0) crypto_hash_sha256_update(&st,buf,r);
        if(ferror(kf)) die("鍵ファイル読み込み失敗"); fclose(kf);
        crypto_hash_sha256_final(&st,secret+pl+1);
    }
    unsigned char head[56],*out,*mid; unsigned long long len,mlen;
    if(enc){ memcpy(head,"KGB2",4); randombytes_buf(head+4,52); }
    else { if(n<152||memcmp(in,"KGB2",4)) die("鍵箱2の暗号データではありません"); memcpy(head,in,56); }
    if(crypto_pwhash(key,96,(char*)secret,pl+33,head+4,4,512UL*1024*1024,crypto_pwhash_ALG_ARGON2ID13))
        die("鍵導出に失敗(メモリ不足)");
    sodium_memzero(pw,sizeof pw); sodium_memzero(pw2,sizeof pw2); sodium_memzero(secret,sizeof secret);

    unsigned char *body; size_t bodylen;
    if(enc){
        const char *name=argv[2],*s;
        for(s=argv[2];*s;s++) if(*s=='/'||*s=='\\') name=s+1;
        size_t nl=strlen(name); if(nl>65535) die("ファイル名が長すぎます");
        size_t total=(6+nl+n+63)/64*64;
        unsigned char *plain=calloc(total,1); mid=malloc(total+16); out=malloc(total+88);
        if(!plain||!mid||!out) die("メモリ不足");
        plain[0]=nl&255; plain[1]=nl>>8; memcpy(plain+2,name,nl);
        for(int i=0;i<4;i++) plain[2+nl+i]=(n>>(8*i))&255;
        memcpy(plain+6+nl,in,n);
        calc(plain,total,key,0);
        crypto_aead_aes256gcm_encrypt(mid,&mlen,plain,total,head,56,NULL,head+20,key+32);
        memcpy(out,head,56);
        crypto_aead_xchacha20poly1305_ietf_encrypt(out+56,&len,mid,mlen,head,56,NULL,head+32,key+64);
        body=out; bodylen=(size_t)len+56;
    } else {
        mid=malloc(n); out=malloc(n); if(!mid||!out) die("メモリ不足");
        if(crypto_aead_xchacha20poly1305_ietf_decrypt(mid,&mlen,NULL,in+56,n-56,head,56,head+32,key+64)||
           crypto_aead_aes256gcm_decrypt(out,&len,NULL,mid,mlen,head,56,head+20,key+32))
            die("復号できません(パスワードか鍵ファイル違い、または破損)");
        calc(out,(size_t)len,key,1);
        size_t nl=len>=6?(size_t)(out[0]|out[1]<<8):0, dl=0;
        if(len<6||nl+6>len) die("形式が不正です");
        for(int i=0;i<4;i++) dl|=(size_t)out[2+nl+i]<<(8*i);
        if(dl>len-6-nl) die("形式が不正です");
        body=out+6+nl; bodylen=dl;
    }
    sodium_memzero(key,sizeof key);
    FILE *o=fopen(argv[3],"wbx"); if(!o) die("出力を作れません(既に存在?)");
    if(enc){
        for(size_t i=0;i<bodylen;i++){
            fprintf(o,"%02X",body[i]);
        }
    } else fwrite(body,1,bodylen,o);
    if(ferror(o)|fclose(o)) die("書き込み失敗");
    return 0;
}
