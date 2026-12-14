// This translation unit uses the MSVC ABI and the locally installed NVIDIA
// FrameView SDK. No copy of the vendor DLL or driver is deployed by this app.
using size_t = unsigned long long;
#include <FvSDK.h>
extern "C" {
void __security_init_cookie();
int fv_open(){
    __security_init_cookie();
    return (int)FvSDK_Initialize();
}
int fv_create(void** out) {
    FvSession s=nullptr;
    auto r=FvSDK_CreateSession(&s);
    *out=s;return (int)r;
}
int fv_start(void* h){return (int)FvSDK_StartSession((FvSession)h);}
int fv_enable(void* h) {
    FvMetricType kind=eFrame;
    return (int)FvSDK_EnableMetrics((FvSession)h,&kind,1);
}
int fv_pipe(void* h,void** pipe){return (int)FvSDK_GetPerFrameDataPipe((FvSession)h,pipe);}
int fv_sample(void* h){return (int)FvSDK_SampleData((FvSession)h,FVSDK_SAMPLEDATA_DONOTWAIT);}
int fv_stop(void* h){return (int)FvSDK_StopSession((FvSession)h);}
int fv_destroy(void* h){return (int)FvSDK_DestroySession((FvSession)h);}
int fv_close(){return (int)FvSDK_Shutdown();}
}
