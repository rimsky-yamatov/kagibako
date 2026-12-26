/* 鍵箱 flash C版 (flash HTML版と同じ形式)
 * build: cc -O2 kagibako_flash.c -lsodium -o kagibako-flash
 * 使い方: kagibako-flash e|d 入力 出力 [鍵ファイル]   (パスワードは対話入力、文字はUTF-8/NFC)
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
#define MAX (500UL*1024*1024)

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

int main(int argc,char **argv){
    if(argc<4||argc>5||(strcmp(argv[1],"e")&&strcmp(argv[1],"d"))) die("usage: kagibako-flash e|d in out [keyfile]");
    int enc=argv[1][0]=='e';
    if(sodium_init()<0||!crypto_aead_aes256gcm_is_available()) die("AES-256-GCM が使えません");
    FILE *f=fopen(argv[2],"rb"); if(!f) die("入力を開けません");
    size_t cap=65536,n=0,r; unsigned char *in=malloc(cap);
    while(in&&(r=fread(in+n,1,cap-n,f))>0){
        n+=r; if(n>MAX+80000) die("大きすぎます");
        if(n==cap) in=realloc(in,cap*=2);
    }
    if(!in||ferror(f)) die("読み込み失敗"); fclose(f);
    if(enc&&n>MAX) die("大きすぎます(500MBまで)");
    static char pw[1024],pw2[1024];
    readpw("パスワード: ",pw,sizeof pw);
    if(enc){
        readpw("もう一度: ",pw2,sizeof pw2);
        if(strcmp(pw,pw2)||strlen(pw)<12) die("不一致、または12文字未満です");
    }
    static unsigned char secret[1024+33],key[32];
    size_t pl=strlen(pw); memcpy(secret,pw,pl);
    if(argc==5){
        FILE *kf=fopen(argv[4],"rb"); if(!kf) die("鍵ファイルを開けません");
        crypto_hash_sha256_state st; crypto_hash_sha256_init(&st);
        unsigned char buf[4096];
        while((r=fread(buf,1,sizeof buf,kf))>0) crypto_hash_sha256_update(&st,buf,r);
        if(ferror(kf)) die("鍵ファイル読み込み失敗"); fclose(kf);
        crypto_hash_sha256_final(&st,secret+pl+1);
    }
    unsigned char head[32],*out; unsigned long long len;
    if(enc){ memcpy(head,"KGF1",4); randombytes_buf(head+4,28); }
    else { if(n<50||memcmp(in,"KGF1",4)) die("鍵箱 flash の暗号データではありません"); memcpy(head,in,32); }
    if(crypto_pwhash(key,32,(char*)secret,pl+33,head+4,3,64UL*1024*1024,crypto_pwhash_ALG_ARGON2ID13))
        die("鍵導出に失敗(メモリ不足)");
    sodium_memzero(pw,sizeof pw); sodium_memzero(pw2,sizeof pw2); sodium_memzero(secret,sizeof secret);

    unsigned char *body; size_t bodylen;
    if(enc){
        const char *name=argv[2],*s;
        for(s=argv[2];*s;s++) if(*s=='/'||*s=='\\') name=s+1;
        size_t nl=strlen(name); if(nl>65535) die("ファイル名が長すぎます");
        unsigned char *plain=malloc(n+nl+2); out=malloc(n+nl+2+48);
        if(!plain||!out) die("メモリ不足");
        plain[0]=nl&255; plain[1]=nl>>8; memcpy(plain+2,name,nl); memcpy(plain+2+nl,in,n);
        memcpy(out,head,32);
        crypto_aead_aes256gcm_encrypt(out+32,&len,plain,n+nl+2,head,32,NULL,head+20,key);
        body=out; bodylen=(size_t)len+32;
    } else {
        out=malloc(n); if(!out) die("メモリ不足");
        if(crypto_aead_aes256gcm_decrypt(out,&len,NULL,in+32,n-32,head,32,head+20,key))
            die("復号できません(パスワードか鍵ファイル違い、または破損)");
        size_t nl=len>=2?(size_t)(out[0]|out[1]<<8):0;
        if(len<2||nl+2>len) die("形式が不正です");
        body=out+2+nl; bodylen=(size_t)len-2-nl;
    }
    sodium_memzero(key,sizeof key);
    FILE *o=fopen(argv[3],"wbx"); if(!o) die("出力を作れません(既に存在?)");
    fwrite(body,1,bodylen,o);
    if(ferror(o)|fclose(o)) die("書き込み失敗");
    return 0;
}
