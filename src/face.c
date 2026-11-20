#ifdef MYSEE_NO_FACE
#include "viewer.h"
int face_detect(const Picture *p,RECT *box,RECT *faces,int max_faces){(void)p;(void)box;(void)faces;(void)max_faces;return 0;}
#else
#include "viewer.h"
#include "lbp_model.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct { float threshold; unsigned short count; } Stage;
typedef struct { float cx,cy,w,h,score; unsigned short votes; } FaceHit;
static unsigned short u16(const unsigned char*p){return (unsigned short)(p[0]|p[1]<<8);}
static unsigned int u32(const unsigned char*p){return (unsigned int)p[0]|(unsigned int)p[1]<<8|(unsigned int)p[2]<<16|(unsigned int)p[3]<<24;}
static int rectsum(const int *ii,int stride,int x,int y,int w,int h){const int *a=ii+y*stride+x,*b=a+w,*c=a+h*stride,*d=c+w;return *a-*b-*c+*d;}
static uint64_t rectsum64(const uint64_t *ii,int stride,int x,int y,int w,int h){const uint64_t *a=ii+y*stride+x,*b=a+w,*c=a+h*stride,*d=c+w;return *a-*b-*c+*d;}

/* Returns the largest face-like window; it is a lightweight frontal-face heuristic. */
int face_detect(const Picture *p,RECT *crop,RECT *faces,int max_faces){
    const unsigned char *m=mysee_lbp_model; int sw=p->w,sh=p->h,x,y,found=0,hit_count=0,best_hit=-1; FaceHit hits[64];RECT face={0,0,0,0};
    unsigned short ns,nf; size_t off; unsigned char *gray=NULL; int *ii=NULL;uint64_t *sqii=NULL;
    crop->left=0;crop->top=0;crop->right=p->w;crop->bottom=p->h;
    /* Keep small faces visible in group photos while bounding the per-photo work. */
    if(p->w>320||p->h>320){float k=320.0f/(p->w>p->h?p->w:p->h);sw=(int)(p->w*k);sh=(int)(p->h*k);}
    if(sw<24||sh<24)return 0;
    ns=u16(m+10);nf=u16(m+12); off=14+(size_t)nf*4;
    gray=(unsigned char*)malloc((size_t)sw*sh);ii=(int*)calloc((size_t)(sw+1)*(sh+1),sizeof(int));sqii=(uint64_t*)calloc((size_t)(sw+1)*(sh+1),sizeof(uint64_t));
    if(!gray||!ii||!sqii)goto done;
    for(y=0;y<sh;y++)for(x=0;x<sw;x++){
        int sx=x*p->w/sw,sy=y*p->h/sh;const unsigned char*q=p->bgra+((size_t)sy*p->w+sx)*4;
        gray[(size_t)y*sw+x]=(unsigned char)((q[2]*77+q[1]*150+q[0]*29)>>8);
    }
    /* Evaluate at several nearest-neighbor pyramid scales, matching the model's 24x24 base window. */
    {float factor;for(factor=1.0f;factor<=(float)(sw<sh?sw:sh)/24.0f;factor*=1.1f){
        int iw=(int)(sw/factor+0.5f),ih=(int)(sh/factor+0.5f),stride=iw+1;unsigned short s;
        if(iw<24||ih<24)break;
        memset(ii,0,(size_t)stride*(ih+1)*sizeof(int));memset(sqii,0,(size_t)stride*(ih+1)*sizeof(uint64_t));
        for(y=0;y<ih;y++){int row=0;uint64_t row2=0;for(x=0;x<iw;x++){int sx=(int)(x*factor),sy=(int)(y*factor);unsigned v=gray[(size_t)sy*sw+sx];row+=(int)v;row2+=(uint64_t)v*v;ii[(size_t)(y+1)*stride+x+1]=ii[(size_t)y*stride+x+1]+row;sqii[(size_t)(y+1)*stride+x+1]=sqii[(size_t)y*stride+x+1]+row2;}}
        for(y=0;y<=ih-24;y+=2)for(x=0;x<=iw-24;x+=2){int pass=1;size_t q=off;int cat;float quality=0;int sum24=rectsum(ii,stride,x,y,24,24);uint64_t sq24=rectsum64(sqii,stride,x,y,24,24);if(sq24-(uint64_t)sum24*sum24/576<120)continue;
            for(s=0;s<ns&&pass;s++){
                float sum=0,threshold;unsigned short n,t;memcpy(&threshold,m+q,4);n=u16(m+q+4);q+=6;
                for(t=0;t<n;t++,q+=52){const unsigned char *node=m+q;unsigned fi=u32(node+8);const unsigned char *f=m+14+(size_t)fi*4;int fx=f[0],fy=f[1],fw=f[2],fh=f[3];
                    int v[9],cx,cy,bits;for(cy=0;cy<3;cy++)for(cx=0;cx<3;cx++)v[cy*3+cx]=rectsum(ii,stride,x+fx+cx*fw,y+fy+cy*fh,fw,fh);
                    cat=(v[0]>=v[4]?128:0)|(v[1]>=v[4]?64:0)|(v[2]>=v[4]?32:0)|(v[5]>=v[4]?16:0)|(v[8]>=v[4]?8:0)|(v[7]>=v[4]?4:0)|(v[6]>=v[4]?2:0)|(v[3]>=v[4]?1:0);
                    bits=(int)u32(node+12+(size_t)(cat>>5)*4);sum+=((bits>>(cat&31))&1)?*(const float*)(node+44):*(const float*)(node+48);
                }
                quality+=sum-threshold;if(sum<threshold-0.0001f)pass=0;
            }
            if(pass){float fx=x*factor*p->w/sw,fy=y*factor*p->h/sh,fw=24*factor*p->w/sw,fh=24*factor*p->h/sh;int hi;
                for(hi=0;hi<hit_count;hi++){float lim=(fw>hits[hi].w?fw:hits[hi].w)*0.32f,ratio=fw/hits[hi].w;if(ratio>0.72f&&ratio<1.4f&&fabsf(fx+fw*0.5f-hits[hi].cx)<lim&&fabsf(fy+fh*0.5f-hits[hi].cy)<lim)break;}
                if(hi==hit_count&&hit_count<64){hits[hi].cx=fx+fw*0.5f;hits[hi].cy=fy+fh*0.5f;hits[hi].w=fw;hits[hi].h=fh;hits[hi].score=quality;hits[hi].votes=0;hit_count++;}
                if(hi<hit_count){FaceHit*h=&hits[hi];float n=(float)h->votes;h->cx=(h->cx*n+fx+fw*0.5f)/(n+1);h->cy=(h->cy*n+fy+fh*0.5f)/(n+1);h->w=(h->w*n+fw)/(n+1);h->h=(h->h*n+fh)/(n+1);h->votes++;if(quality>h->score)h->score=quality;}
            }
        }
    }}
    /* Merge the three largest stable detections into the single protection box. */
    if(max_faces>0&&faces){
        int top[3]={-1,-1,-1},i,k;int64_t area[3]={0,0,0};
        for(x=0;x<hit_count;x++)if(hits[x].votes>=2){
            RECT r;int64_t a;int pos;
            r.left=(int)(hits[x].cx-hits[x].w*0.5f);r.right=(int)(hits[x].cx+hits[x].w*0.5f);
            r.top=(int)(hits[x].cy-hits[x].h*0.5f);r.bottom=(int)(hits[x].cy+hits[x].h*0.5f);
            a=(int64_t)(r.right-r.left)*(r.bottom-r.top);
            for(pos=0;pos<3;pos++)if(a>area[pos]){
                for(k=2;k>pos;k--){area[k]=area[k-1];top[k]=top[k-1];}
                area[pos]=a;top[pos]=x;break;
            }
        }
        for(i=0;i<3&&top[i]>=0;i++){
            FaceHit*h=&hits[top[i]];RECT r;
            r.left=(int)(h->cx-h->w*0.5f);r.right=(int)(h->cx+h->w*0.5f);
            r.top=(int)(h->cy-h->h*0.5f);r.bottom=(int)(h->cy+h->h*0.5f);
            if(!found)face=r;else{
                if(r.left<face.left)face.left=r.left;if(r.right>face.right)face.right=r.right;
                if(r.top<face.top)face.top=r.top;if(r.bottom>face.bottom)face.bottom=r.bottom;
            }
            found++;
        }
        if(!found){
            for(x=0;x<hit_count;x++)if(best_hit<0||hits[x].votes>hits[best_hit].votes||
                (hits[x].votes==hits[best_hit].votes&&hits[x].score>hits[best_hit].score))best_hit=x;
            if(best_hit>=0&&hits[best_hit].votes>=1){
                FaceHit*h=&hits[best_hit];face.left=(int)(h->cx-h->w*0.5f);face.right=(int)(h->cx+h->w*0.5f);
                face.top=(int)(h->cy-h->h*0.5f);face.bottom=(int)(h->cy+h->h*0.5f);found=1;
            }
        }
        if(found){faces[0]=face;*crop=face;found=1;}
    }
done: if(gray)free(gray);if(ii)free(ii);if(sqii)free(sqii);return found;
}
#endif
void face_layout_crop(int iw,int ih,const RECT *faces,int face_count,int tw,int th,RECT *crop){
    int cw,ch,maxx,maxy,nx=0,ny=0,i,xi,yi,bestx=0,besty=0;int xs[3+MYSEE_MAX_FACES*3],ys[3+MYSEE_MAX_FACES*3];double best=-1.0;
    if(tw<=0||th<=0||iw<=0||ih<=0){crop->left=0;crop->top=0;crop->right=iw;crop->bottom=ih;return;}
    /* Use the largest target-aspect crop, so the photo fills the cell without face-driven zoom. */
    if((int64_t)iw*th>(int64_t)ih*tw){ch=ih;cw=(int)((int64_t)ih*tw/th);}else{cw=iw;ch=(int)((int64_t)iw*th/tw);}
    if(cw<1)cw=1;if(ch<1)ch=1;maxx=iw-cw;maxy=ih-ch;
    xs[nx++]=0;xs[nx++]=maxx;ys[ny++]=0;ys[ny++]=maxy;xs[nx++]=maxx/2;ys[ny++]=maxy/2;
    if(face_count>MYSEE_MAX_FACES)face_count=MYSEE_MAX_FACES;
    for(i=0;i<face_count;i++){
        int candx[3]={(faces[i].left+faces[i].right)/2-cw/2,faces[i].left,faces[i].right-cw};
        int candy[3]={(faces[i].top+faces[i].bottom)/2-ch/2,faces[i].top,faces[i].bottom-ch},k;
        for(k=0;k<3;k++){if(candx[k]<0)candx[k]=0;if(candx[k]>maxx)candx[k]=maxx;if(candy[k]<0)candy[k]=0;if(candy[k]>maxy)candy[k]=maxy;xs[nx++]=candx[k];ys[ny++]=candy[k];}
    }
    for(yi=0;yi<ny;yi++)for(xi=0;xi<nx;xi++){
        int full=0,x=xs[xi],y=ys[yi];double coverage=0.0,center_shift;
        for(i=0;i<face_count;i++){
            int l=faces[i].left>x?faces[i].left:x,t=faces[i].top>y?faces[i].top:y;
            int r=faces[i].right<x+cw?faces[i].right:x+cw,b=faces[i].bottom<y+ch?faces[i].bottom:y+ch;
            int area=(faces[i].right-faces[i].left)*(faces[i].bottom-faces[i].top),inside=(r>l&&b>t)?(r-l)*(b-t):0;
            if(area>0){double ratio=(double)inside/area;coverage+=ratio;if(ratio>0.999)full++;}
        }
        center_shift=(double)abs(x-maxx/2)+abs(y-maxy/2);
        {double score=full*1000000.0+coverage*1000.0-center_shift;if(score>best){best=score;bestx=x;besty=y;}}
    }
    crop->left=bestx;crop->top=besty;crop->right=bestx+cw;crop->bottom=besty+ch;
}
