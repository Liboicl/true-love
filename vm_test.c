// SPDX-License-Identifier: GPL-2.0-or-later

#include "vm.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 static tl_graphics g;archive a={0};tl_vm v;
 const uint8_t data[]={0,12,0,10,'v','e','r',' ','1','.','1','7',0x31,0,0x3c,5,5,0,0,0,0,0x32,0,0x23,3,3,3,1};
 graphics_init(&g);g.surface[1].palette[1][0]=200;
 assert(!vm_open(&v,data,sizeof data,&g,&a));assert(vm_step(&v,0)==VM_OK&&g.blank);
 //v.scripts = &scripts;
 assert(vm_step(&v,0)==VM_OK&&g.surface[0].palette[1][0]==200);
 assert(vm_step(&v,0)==VM_OK&&!g.blank&&g.fading);
 assert(vm_step(&v,100)==VM_WAIT);assert(vm_step(&v,533)==VM_UNSUPPORTED);
 assert(g.display[1][0]==200&&v.script.pc==v.last.offset&&v.last.opcode==0x23);
 puts("VM tests passed");return 0;
}
