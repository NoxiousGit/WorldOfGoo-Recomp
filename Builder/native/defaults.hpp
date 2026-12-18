// Diagnostic NSUserDefaults data domain. Names are encoded, values are opaque.
// Never open a real app data path, never synthesize a record.
static Obj dataClass;
struct Blob {P isa;size_t n;P bytes;};
static void dropBlob(P p){discard(((Blob*)p)->bytes);discard(p);}
static P copyData(P,const char*,P payload,size_t n){
    if(n>1024*1024||(!payload&&n))stop("NSData range");
    auto *p=(Blob*)obtain(sizeof(Blob));
    *p={(P)&dataClass,n,obtain(n)};
    if(n)memcpy(p->bytes,payload,n);
    return autorelease((P)p,dropBlob);
}
static size_t dataLength(P obj,const char*){return ((Blob*)obj)->n;}
static P dataBytes(P obj,const char*){return ((Blob*)obj)->bytes;}
static int domain(){
    if(strncmp(docs,"/data/local/tmp/goo-native.",27)||!strchr(docs+27,'/'))stop("test domain confinement");
    int d=open(docs,O_DIRECTORY|O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if(d<0)stop("defaults domain");
    return d;
}
static void prefName(char (&dest)[220],const char *key){
    if(!*key||strlen(key)>96)stop("preference name");
    strcpy(dest,"pref-");size_t i=5;
    for(auto *p=(byte*)key;*p;p++,i+=2)snprintf(dest+i,3,"%02x",*p);
}
static P readDefault(const char *key){
    char name[220];prefName(name,key);
    int d=domain(),fd=openat(d,name,O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    int err=errno;close(d);
    if(fd<0){
        if(err==ENOENT)return nullptr;
        stop("read preferences",key);
    }
    struct stat st;
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_size<0||st.st_size>1024*1024)stop("invalid data preference");
    size_t n=st.st_size;
    P tmp=obtain(n);
    FILE *f=fdopen(fd,"rb");
    if(!f||fread(tmp,1,n,f)!=n||fclose(f))stop("short preference");
    printf("NSUserDefaults read key=%s bytes=%zu\n",key,n);
    P result=copyData(nullptr,nullptr,tmp,n);discard(tmp);return result;
}
static void writeDefault(P,const char*,P valueObject,P nameObject){
    if(!valueObject||at<P>(valueObject,0)!=(P)&dataClass)stop("nondata preference");
    auto &b=*(Blob*)valueObject;
    const char *key=value(nameObject);
    char name[220];prefName(name,key);
    int d=domain(),fd=openat(d,".pending",O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0)stop("defaults transaction start");
    FILE *f=fdopen(fd,"wb");
    if(!f||fwrite(b.bytes,1,b.n,f)!=b.n||fflush(f)||fsync(fd)||fclose(f)||renameat(d,".pending",d,name))
        stop("defaults transaction failure");
    close(d);
    printf("NSUserDefaults wrote key=%s bytes=%zu\n",key,b.n);
}
static bool syncDefaults(P,const char*){
    int d=domain();int rc=fsync(d);close(d);
    printf("NSUserDefaults synchronize rc=%d\n",rc);return rc==0;
}
