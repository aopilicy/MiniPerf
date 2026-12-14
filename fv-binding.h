#pragma once
extern "C" {
int fv_open();
int fv_create(void** out);
int fv_start(void* h);
int fv_enable(void* h);
int fv_pipe(void* h,void** pipe);

int fv_sample(void* h);
int fv_stop(void* h);
int fv_destroy(void* h);
int fv_close();
}
