/* 文件说明：该测试或探针源文件的独立功能验证入口。 */
#include <stdio.h>
#include "viewer.h"

/* 中文说明：检查裁剪框是否为保护区域留下足够显示像素边界。 */
static int has_margin(RECT crop,RECT face,int tw,int th){
    int mx=(MYSEE_FACE_CROP_MARGIN*(crop.right-crop.left)+tw-1)/tw;
    int my=(MYSEE_FACE_CROP_MARGIN*(crop.bottom-crop.top)+th-1)/th;
    return crop.left<=face.left-mx&&crop.top<=face.top-my&&
        crop.right>=face.right+mx&&crop.bottom>=face.bottom+my;
}

/* 中文说明：运行裁剪算法并检查结果是否保留目标区域。 */
static void fit_crop(RECT *crop,int tw,int th){
    int cw=crop->right-crop->left,ch=crop->bottom-crop->top;
    if((int64_t)cw*th>(int64_t)ch*tw){int nw=(int)((int64_t)ch*tw/th);crop->left+=(cw-nw)/2;crop->right=crop->left+nw;}
    else{int nh=(int)((int64_t)cw*th/tw);crop->top+=(ch-nh)/2;crop->bottom=crop->top+nh;}
}

/* 中文说明：校验多组裁剪几何案例都满足人脸保护边距。 */
int main(void){
    RECT crop,face={300,380,500,480};
    face_layout_crop(800,1200,&face,1,1920,1080,&crop);fit_crop(&crop,1920,1080);
    if(crop.right-crop.left!=800||crop.bottom-crop.top!=450||!has_margin(crop,face,1920,1080))return 1;
    printf("PASS landscape-cell portrait image crop=(%ld,%ld)-(%ld,%ld) margin=16 display px\n",crop.left,crop.top,crop.right,crop.bottom);

    face.left=380;face.top=300;face.right=480;face.bottom=500;
    face_layout_crop(1200,800,&face,1,384,1080,&crop);fit_crop(&crop,384,1080);
    if(crop.right-crop.left!=284||crop.bottom-crop.top!=798||!has_margin(crop,face,384,1080))return 2;
    printf("PASS narrow portrait-cell landscape image crop=(%ld,%ld)-(%ld,%ld) margin=16 display px\n",crop.left,crop.top,crop.right,crop.bottom);

    face.left=0;face.top=300;face.right=180;face.bottom=500;
    face_layout_crop(1200,800,&face,1,384,1080,&crop);fit_crop(&crop,384,1080);
    if(crop.left>face.left||crop.right<face.right)return 3;
    printf("PASS source-edge face retained when full margin is impossible\n");

    face.left=625;face.top=200;face.right=975;face.bottom=600;
    face_layout_crop(1200,800,&face,1,384,1080,&crop);fit_crop(&crop,384,1080);
    if(crop.right-crop.left!=284||abs(crop.left+crop.right-face.left-face.right)>2||
       crop.top>face.top||crop.bottom<face.bottom){
        printf("FAIL oversized crop=(%ld,%ld)-(%ld,%ld) face=(%ld,%ld)-(%ld,%ld)\n",crop.left,crop.top,crop.right,crop.bottom,face.left,face.top,face.right,face.bottom);return 5;
    }
    printf("PASS oversized guard centered crop=(%ld,%ld)-(%ld,%ld)\n",crop.left,crop.top,crop.right,crop.bottom);

    face_layout_crop(1200,800,NULL,0,1920,1080,&crop);fit_crop(&crop,1920,1080);
    if(crop.left!=0||crop.right!=1200||crop.top!=62||crop.bottom!=737)return 4;
    printf("PASS no-face centered crop unchanged\n");
    return 0;
}
