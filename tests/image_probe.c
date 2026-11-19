#include <stdio.h>
#include "viewer.h"
int wmain(int argc,wchar_t**argv){Picture p={0};if(argc!=2)return 2;if(!image_load(argv[1],&p)){wprintf(L"decode_failed\n");return 1;}wprintf(L"jpeg=%dx%d face_detected=%d protected_crop=%ld,%ld,%ld,%ld\n",p.w,p.h,p.has_face,p.face.left,p.face.top,p.face.right,p.face.bottom);image_free(&p);return 0;}
