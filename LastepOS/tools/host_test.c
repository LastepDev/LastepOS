#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gui.h"
void plat_time(int*h,int*m,int*s){*h=14;*m=37;*s=42;}
void plat_date(int*d,int*mo,int*y){*d=10;*mo=12;*y=2026;}
void plat_cpu(char*o){strcpy(o,"GenuineIntel");}
int plat_ram_mb(void){return 256;}
int plat_disk_ok(void){return 1;}
static unsigned char disk[1<<20];
int plat_disk_read(u32 l,void*b,int n){memcpy(b,disk+l*512,n*512);return 1;}
int plat_disk_write(u32 l,const void*b,int n){memcpy(disk+l*512,b,n*512);return 1;}
void*plat_exec_mem(void){return 0;}
void plat_beep(int hz){(void)hz;}
void plat_serial_put(u8 c){(void)c;}
int plat_serial_get(void){return -1;}
static u32 *fb;
static void shot(const char*n){gui_render();FILE*f=fopen(n,"wb");fprintf(f,"P6\n800 600\n255\n");for(int i=0;i<SW*SH;i++){u8 c[3]={fb[i]>>16,fb[i]>>8,fb[i]};fwrite(c,1,3,f);}fclose(f);}
static void click(int x,int y){gui_mouse_abs(x,y,0);gui_mouse_abs(x,y,1);gui_mouse_abs(x,y,0);}
int main(void){
 fb=malloc(SW*SH*4);u32*w=malloc(SW*SH*4),*t=malloc(SW*SH*4);
 gui_init(fb,w,t);gui_tick(1000);shot("/tmp/s1.ppm");
 click(400,30);click(400,300);   /* закрыть About мимо; */
 click(150,570);gui_tick(1500);shot("/tmp/s2.ppm");      /* Пуск */
 gui_char('c');gui_char('a');shot("/tmp/s3.ppm");
 gui_char(27);click(430,300);gui_tick(2000);shot("/tmp/s4.ppm");
 click(150,570);gui_char(0x43);gui_char(0x61);gui_char(0x6c);gui_char(10);click(500,300);shot("/tmp/s5.ppm");return 0;}
