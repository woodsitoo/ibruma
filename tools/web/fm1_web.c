/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 hertzzz contributors */
/* The firmware in a web page (index.html): its buttons, knobs, keys, screen and sound. */
#define UI_TEST_NO_MAIN 1
#include "tests/ui_test.c"
#undef __attribute__
#define X(n) __attribute__((export_name(#n)))
static uint8_t rgba[240*240*4]; static float aud[2*4096];
X(init) void w_init(void){ui_power_on();events_block(CTL);keys_plain();palette_set(0);fm1_ms=20000;}
X(btn) void w_btn(uint32_t b,uint32_t d){uint32_t m=1u<<panel.btn[b];if(d){if(!(fm1_in.buttons&m)){fm1_in.buttons|=m;host_pressed|=m;}}else fm1_in.buttons&=~m;}
X(key) void w_key(uint32_t k,uint32_t d){uint32_t m=1u<<k;if(d){fm1_in.notes|=m;host_notes|=m;}else fm1_in.notes&=~m;}
X(enc) void w_enc(uint32_t e,int32_t s){host_enc[panel.enc[e]]+=s*panel.dir[e];}
X(audio) float*w_audio(uint32_t n){static int32_t o[2*CTL];for(uint32_t i=0;i+CTL<=n;i+=CTL){mix_block(o,CTL);click_render(o,CTL);uis_render(o,CTL);for(uint32_t j=0;j<2*CTL;j++)aud[2*i+j]=(float)o[j]/32768.0f;}return aud;}
X(ctl) uint32_t w_ctl(void){return CTL;}
X(fs) uint32_t w_fs(void){return FS;}
X(frame) uint8_t*w_frame(uint32_t ms){fm1_ms+=ms;host_ticks+=ms*1000u;ui_input();ui_draw();for(uint32_t i=0;i<57600u;i++){uint16_t c=swap16(host_screen[i]);rgba[4*i]=(c>>11)*255/31;rgba[4*i+1]=((c>>5)&63)*255/63;rgba[4*i+2]=(c&31)*255/31;rgba[4*i+3]=255;}return rgba;}
X(title) const char*w_title(void){return ui.menu?"MENU":ui.home?"HOME":PAGES[ui.page].title;}
X(st) uint32_t w_st(uint32_t w){track_t*t=TSEL;uint32_t i,n=0;switch(w){case 0:return ui.layer;case 1:return song.playing;case 2:return song.sel;case 3:return song.rec;case 4:return ui.menu_sel;case 5:return t->p[P_CHRD];case 6:return gtr_set[GS_ON];case 7:return t->p[P_AMODE];case 8:return song_sig;case 9:return song.g[G_BPM];case 10:return settings_click;case 11:for(i=0;i<16;i++)n+=trk[3].step[i].hit!=0;return n;case 12:return t->eng_req*256u+t->preset;case 13:return ui.lock;case 14:return t->p[P_FXTYPE];case 15:return t->p[P_LEVEL];case 16:return t->p[P_ARATE];case 17:for(i=0;i<NELEM(recording);i++)n+=recording[i].vel!=0;return n;case 18:return vis.on||mol.full;case 19:return t->p[P_SCALE]*16u+t->p[P_ROOT];case 20:return t->p[P_E0]*1000000u+t->p[P_E1]*10000u+t->p[P_E2]*100u+t->p[P_E3];case 21:return punch.req+1;case 22:return t->p[P_CHOLD];case 23:return gtr_set[GS_PAT];case 24:return ui.menu;}return 0;}
X(led) uint32_t w_led(uint32_t k){return play_key_led(TSEL,k);}
X(mute) void w_mute(uint32_t v){song.master_q12=v;midi_master_physical_q12=v;}
X(home) void w_home(uint32_t tr){transport_req=2;events_block(CTL);fm1_in.buttons=fm1_in.notes=0;events_block(CTL);song.rec=0;ui.lock=0;ui.layer=0;ui.ly=0;menu_close();pop_close();gtr_set[GS_ON]=0;trk[0].p[P_CHRD]=0;trk[0].p[P_AMODE]=0;settings_click=CLICK_OFF;memset(ui.fam_last,0,sizeof ui.fam_last);lst.row=lst.first=0;ui.menu_sel=0;go_home();track_select(tr);ui.msg_t=0;events_block(CTL);}
