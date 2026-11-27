#ifndef _UI_APPS_H_
#define _UI_APPS_H_

const char *ui_app_name(int idx);
const char *ui_app_icon(int idx);
lv_obj_t *ui_app_view(lv_obj_t *parent, const char *nombre);
int ui_app_count(void);

#endif