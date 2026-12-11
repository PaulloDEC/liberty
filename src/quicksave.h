/* Enhanced: quicksave / quickload during play (quicksave.c) */
#ifndef QUICKSAVE_H
#define QUICKSAVE_H
extern int qs_save_request, qs_load_request;     /* set by the platform (key / button) */
extern void (*qs_notice_hook)(const char *msg);  /* "Quicksaved" etc. on screen */
void qs_service(int in_prediction);              /* m_keys */
void qs_save(void);
void qs_load(void);
#endif
