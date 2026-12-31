#include "gpxlib.h"
#define S 16
static int px,py,fx,fy,cx,cy,kx,ky,gx,gy,bx,by,bvx,bvy,sa,sb,pause,cool;
static int ab(int v){return v<0?-v:v;}
static int sg(int v){return v>0?1:(v<0?-1:0);}
static int cl(int v,int a,int b){return v<a?a:(v>b?b:v);}
static int proche(int ex,int ey,int r){int dx=(bx>>4)-ex,dy=(by>>4)-ey;return dx*dx+dy*dy<r*r;}
static void fric(int*v){*v-=(*v>>4)+sg(*v);if(ab(*v)<2)*v=0;}
static void box(int x,int y,int r,int g,int b){gpx_color(r,g,b);gpx_rect(x-4,y-4,9,9);}
static void reset(void){
  px=100;py=90;fx=1;fy=0;cx=220;cy=90;kx=20;ky=90;gx=300;gy=90;
  bx=160*S;by=90*S;bvx=0;bvy=0;cool=0;
}
void _start(void){
  int pf=0;sa=0;sb=0;pause=0;reset();
  for(;;){
    struct GpxPad p;gpx_read_pad(&p);
    int fe=p.fire&&!pf;pf=p.fire;
    int mx=p.right-p.left,my=p.down-p.up;
    int fin=(sa>=5||sb>=5);
    if(fin){if(fe){sa=0;sb=0;reset();}}
    else if(pause>0){pause--;if(pause==0)reset();}
    else{
      px=cl(px+mx*2,10,310);py=cl(py+my*2,16,170);
      if(mx||my){fx=mx;fy=my;}
      if(proche(px,py,8)){bvx=((bx>>4)-px)*6+mx*28;bvy=((by>>4)-py)*6+my*28;}
      if(fe&&proche(px,py,13)){bvx=fx*90;bvy=fy*90;}
      int tx=bx>>4,ty=by>>4;
      cx+=sg(tx-cx);cy+=sg(ty-cy);
      if(cool>0)cool--;
      if(proche(cx,cy,8)){
        if(cool==0){bvx=-70;bvy=sg(90-ty)*30;cool=20;}
        else{bvx=((bx>>4)-cx)*6;bvy=((by>>4)-cy)*6;}
      }
      ky=cl(ky+sg(ty-ky),72,108);gy=cl(gy+sg(ty-gy),72,108);
      if(proche(kx,ky,9)){bvx=48;bvy=((by>>4)-ky)*8;}
      if(proche(gx,gy,9)){bvx=-48;bvy=((by>>4)-gy)*8;}
      bx+=bvx;by+=bvy;fric(&bvx);fric(&bvy);
      if(by<16*S){by=16*S;bvy=-bvy;}
      if(by>172*S){by=172*S;bvy=-bvy;}
      if(bx<8*S){if(by>=70*S&&by<=110*S){sb++;pause=90;}else{bx=8*S;bvx=-bvx;}}
      if(bx>312*S){if(by>=70*S&&by<=110*S){sa++;pause=90;}else{bx=312*S;bvx=-bvx;}}
    }
    gpx_color(0,0,0);gpx_rect(0,0,320,180);
    gpx_color(30,120,40);gpx_rect(8,14,304,158);
    gpx_color(255,255,255);gpx_rect(8,14,304,2);gpx_rect(8,170,304,2);
    gpx_rect(8,14,2,158);gpx_rect(310,14,2,158);gpx_rect(159,14,2,158);
    gpx_circle(160,92,22);gpx_color(30,120,40);gpx_circle(160,92,20);
    gpx_color(255,255,255);gpx_rect(159,14,2,158);
    gpx_color(230,230,230);gpx_rect(2,70,6,40);gpx_rect(312,70,6,40);
    box(px,py,60,120,255);box(kx,ky,30,70,200);
    box(cx,cy,255,70,70);box(gx,gy,200,30,30);
    gpx_color(255,255,255);gpx_rect((bx>>4)-2,(by>>4)-2,5,5);
    char s[6]={'0'+sa,' ','-',' ','0'+sb,0};
    gpx_text_center(160,3,s,255,255,255,1);
    if(fin)gpx_text_center(160,80,sa>sb?"GAGNE !":"PERDU !",255,255,0,2);
    else if(pause>0)gpx_text_center(160,80,"BUT !",255,255,0,2);
    gpx_frame();
  }
}
