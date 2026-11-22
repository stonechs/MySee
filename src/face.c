/* 文件说明：紧凑 LBP 模型运行时、人脸候选筛选及显示格裁剪保护算法。 */
#ifdef MYSEE_NO_FACE
#include "viewer.h"
/* 中文说明：正常构建扫描 LBP 模型并合并候选人脸；MYSEE_NO_FACE 构建则返回无检测。 */
int face_detect(const Picture *p,RECT *box,RECT *faces,int max_faces){(void)p;(void)box;(void)faces;(void)max_faces;return 0;}
#else
#include "viewer.h"
#include "lbp_model.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

typedef struct { float threshold; unsigned short count; } Stage;
typedef struct { float cx,cy,w,h,score; unsigned short votes; } FaceHit;
/* 中文说明：从模型二进制按小端格式读取 16 位无符号数。 */
static unsigned short u16(const unsigned char*p){return (unsigned short)(p[0]|p[1]<<8);}
/* 中文说明：从模型二进制按小端格式读取 32 位无符号数。 */
static unsigned int u32(const unsigned char*p){return (unsigned int)p[0]|(unsigned int)p[1]<<8|(unsigned int)p[2]<<16|(unsigned int)p[3]<<24;}
/* 中文说明：用积分图计算矩形区域的像素和。 */
static int rectsum(const int *ii,int stride,int x,int y,int w,int h){const int *a=ii+y*stride+x,*b=a+w,*c=a+h*stride,*d=c+w;return *a-*b-*c+*d;}
/* 中文说明：用 64 位积分图计算矩形区域平方和。 */
static uint64_t rectsum64(const uint64_t *ii,int stride,int x,int y,int w,int h){const uint64_t *a=ii+y*stride+x,*b=a+w,*c=a+h*stride,*d=c+w;return *a-*b-*c+*d;}

/* Returns the largest face-like window; it is a lightweight frontal-face heuristic. */
/* 中文说明：正常构建扫描 LBP 模型并合并候选人脸；MYSEE_NO_FACE 构建则返回无检测。 */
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
/* 中文说明：选择填满显示格且尽量保留人脸和边距的裁剪位置。 */
void face_layout_crop(int iw,int ih,const RECT *faces,int face_count,int tw,int th,RECT *crop){
    int cw,ch,maxx,maxy,margin_x,margin_y,nx=0,ny=0,i,xi,yi,bestx=0,besty=0,best_full=-1,best_margin_full=-1,best_face_center_shift=0;
    int xs[3+MYSEE_MAX_FACES*5],ys[3+MYSEE_MAX_FACES*5];double best_coverage=-1.0,best_margin_coverage=-1.0,best_center_shift=0.0;
    if(tw<=0||th<=0||iw<=0||ih<=0){crop->left=0;crop->top=0;crop->right=iw;crop->bottom=ih;return;}
    /* Use the largest target-aspect crop, so the photo fills the cell without face-driven zoom. */
    if((int64_t)iw*th>(int64_t)ih*tw){ch=ih;cw=(int)((int64_t)ih*tw/th);}else{cw=iw;ch=(int)((int64_t)iw*th/tw);}
    if(cw<1)cw=1;if(ch<1)ch=1;maxx=iw-cw;maxy=ih-ch;
    margin_x=(int)(((int64_t)MYSEE_FACE_CROP_MARGIN*cw+tw-1)/tw);
    margin_y=(int)(((int64_t)MYSEE_FACE_CROP_MARGIN*ch+th-1)/th);
    xs[nx++]=0;xs[nx++]=maxx;ys[ny++]=0;ys[ny++]=maxy;xs[nx++]=maxx/2;ys[ny++]=maxy/2;
    if(face_count>MYSEE_MAX_FACES)face_count=MYSEE_MAX_FACES;
    for(i=0;i<face_count;i++){
        int candx[5]={(faces[i].left+faces[i].right)/2-cw/2,faces[i].left-margin_x,
            faces[i].right+margin_x-cw,faces[i].left,faces[i].right-cw};
        int candy[5]={(faces[i].top+faces[i].bottom)/2-ch/2,faces[i].top-margin_y,
            faces[i].bottom+margin_y-ch,faces[i].top,faces[i].bottom-ch},k;
        for(k=0;k<5;k++){if(candx[k]<0)candx[k]=0;if(candx[k]>maxx)candx[k]=maxx;if(candy[k]<0)candy[k]=0;if(candy[k]>maxy)candy[k]=maxy;xs[nx++]=candx[k];ys[ny++]=candy[k];}
    }
    for(yi=0;yi<ny;yi++)for(xi=0;xi<nx;xi++){
        int full=0,margin_full=0,x=xs[xi],y=ys[yi],face_center_shift=0;double coverage=0.0,margin_coverage=0.0,center_shift;int better;
        for(i=0;i<face_count;i++){
            int fl=faces[i].left,ft=faces[i].top,fr=faces[i].right,fb=faces[i].bottom;
            int l=fl>x?fl:x,t=ft>y?ft:y,r=fr<x+cw?fr:x+cw,b=fb<y+ch?fb:y+ch;
            int64_t area=(int64_t)(fr-fl)*(fb-ft),inside=(r>l&&b>t)?(int64_t)(r-l)*(b-t):0;
            int gl=fl-margin_x,gt=ft-margin_y;
            int gr=fr+margin_x,gb=fb+margin_y;
            int il,it,ir,ib;int64_t guard_area,guard_inside;
            face_center_shift+=abs(2*x+cw-fl-fr)+abs(2*y+ch-ft-fb);
            if(gl<0)gl=0;if(gt<0)gt=0;if(gr>iw)gr=iw;if(gb>ih)gb=ih;
            il=gl>x?gl:x;it=gt>y?gt:y;ir=gr<x+cw?gr:x+cw;ib=gb<y+ch?gb:y+ch;
            guard_area=(int64_t)(gr-gl)*(gb-gt);guard_inside=(ir>il&&ib>it)?(int64_t)(ir-il)*(ib-it):0;
            if(area>0){double ratio=(double)inside/area;coverage+=ratio;if(ratio>0.999)full++;}
            if(guard_area>0){double ratio=(double)guard_inside/guard_area;margin_coverage+=ratio;if(ratio>0.999)margin_full++;}
        }
        center_shift=(double)abs(x-maxx/2)+abs(y-maxy/2);
        better=full>best_full||
            (full==best_full&&(coverage>best_coverage+1e-9||
            (coverage>=best_coverage-1e-9&&(margin_full>best_margin_full||
            (margin_full==best_margin_full&&(margin_coverage>best_margin_coverage+1e-9||
            (margin_coverage>=best_margin_coverage-1e-9&&(face_center_shift<best_face_center_shift||
            (face_center_shift==best_face_center_shift&&center_shift<best_center_shift)))))))));
        if(better){best_full=full;best_coverage=coverage;best_margin_full=margin_full;best_margin_coverage=margin_coverage;best_face_center_shift=face_center_shift;best_center_shift=center_shift;bestx=x;besty=y;}
    }
    crop->left=bestx;crop->top=besty;crop->right=bestx+cw;crop->bottom=besty+ch;
}
