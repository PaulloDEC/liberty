#ifndef GAME_H
#define GAME_H
void m_draw_player(void);
#endif
void m_state_stand(void);
void m_state_respawn(void);
void m_state_duck(void);
void m_state_walk_right(void);
void m_state_walk_left(void);
void m_state_fidget(void);
void m_state_fall(void);
void m_state_jet(void);
void m_conveyors(void);
void m_check_dying(void);
void m_check_weapon(void);
void m_fire_w2(void); void m_fire_w3(void); void m_fire_w4(void); void m_fire_w5(void); void m_fire_w6(void);
void m_fire_flame(void);
void m_save_cfg(void); void m_exit(uint8_t code); void m_camera(void); void m_state_lift(void); void m_state_shop(void);
void m_state_die_blast(void); void m_state_die_drop(void); void m_state_die_fall(void); void m_player_tick(void); void m_level_intro(void); void m_frame(void);
void m_hud_captives(void); void m_hud_zone(void); void m_hud_score(void); void m_hud_credits(void); void m_hud(uint8_t force); void m_hud_message(void); void m_radar(void);
void m_keys(void);
void m_wipe(void); void m_level_done(void); void m_frame_render(void); void m_draw_scene(void); void m_spec_frame(void);
extern void (*m_interp_hook)(int phase);
extern int m_fix_prompts, m_scene_no_boss_bar, m_in_session;
extern int m_options_request, m_game_running;
extern int m_pad_active, m_prelevel_wait, m_pad_save;   /* Enhanced: controller hints, pad Y = F2 before a level */            /* Enhanced: the pad's Start asks for Game Options in play */
extern void (*m_options_hook)(void);     /* ... which the platform shows (menus.c mn_options) */
int m_boss_bar_end(void);     /* Enhanced: Y/N prompts answer N properly */
void m_load_map(void); void m_level_intro(void);
void m_demo_play(void); void m_demo_record(void); void m_demo_setup(void); void m_pause(void); void m_quit_prompt(void);
void m_outline(uint32_t buf, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t stride, uint8_t c); void m_save_menu(void); void m_help(void);
void m_load_cfg(void); void m_prelevel(void); void m_load_sfx(void); void m_load_assets(void); void m_session(void); void g_gfx_init(void); void e_engine_init(void); void m_main(void);
