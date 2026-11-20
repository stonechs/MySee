#include <stdio.h>
#include "viewer.h"

static int has_margin(RECT crop,RECT face){
    return crop.left<=face.left-MYSEE_FACE_CROP_MARGIN&&
        crop.top<=face.top-MYSEE_FACE_CROP_MARGIN&&
        crop.right>=face.right+MYSEE_FACE_CROP_MARGIN&&
        crop.bottom>=face.bottom+MYSEE_FACE_CROP_MARGIN;
}

int main(void){
    RECT crop,face={300,380,500,480};
    face_layout_crop(800,1200,&face,1,16,9,&crop);
    if(crop.right-crop.left!=800||crop.bottom-crop.top!=450||!has_margin(crop,face))return 1;
    printf("PASS portrait crop=(%ld,%ld)-(%ld,%ld) margin=16\n",crop.left,crop.top,crop.right,crop.bottom);

    face.left=380;face.top=300;face.right=480;face.bottom=500;
    face_layout_crop(1200,800,&face,1,9,16,&crop);
    if(crop.right-crop.left!=450||crop.bottom-crop.top!=800||!has_margin(crop,face))return 2;
    printf("PASS landscape crop=(%ld,%ld)-(%ld,%ld) margin=16\n",crop.left,crop.top,crop.right,crop.bottom);

    face.left=0;face.top=300;face.right=180;face.bottom=500;
    face_layout_crop(1200,800,&face,1,9,16,&crop);
    if(crop.left>face.left||crop.right<face.right)return 3;
    printf("PASS source-edge face retained when full margin is impossible\n");

    face_layout_crop(1200,800,NULL,0,16,9,&crop);
    if(crop.left!=0||crop.right!=1200||crop.top!=62||crop.bottom!=737)return 4;
    printf("PASS no-face centered crop unchanged\n");
    return 0;
}
