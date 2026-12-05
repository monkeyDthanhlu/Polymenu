#include <jni.h>
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <android/log.h>
#include <pthread.h>
#include <unistd.h>
#include <dlfcn.h>
#include <cstdint>
#include <sys/mman.h>
#include <cstdio>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "MenuMod", __VA_ARGS__)

typedef EGLBoolean (*eglSwapBuffers_t)(EGLDisplay, EGLSurface);
static eglSwapBuffers_t orig_eglSwapBuffers = nullptr;
static bool g_init = false;
static int g_width = 0, g_height = 0;

void DrawESP() {
    glClearColor(1.0f, 0.0f, 0.0f, 1.0f); 
    glClear(GL_COLOR_BUFFER_BIT); 
}

EGLBoolean hook_eglSwapBuffers(EGLDisplay dpy, EGLSurface surf) {
    if (!g_init) {
        eglQuerySurface(dpy, surf, EGL_WIDTH, &g_width);
        eglQuerySurface(dpy, surf, EGL_HEIGHT, &g_height);
        g_init = true;
    }
    DrawESP(); 
    return orig_eglSwapBuffers(dpy, surf);
}

void do_hook(void* target, void* replace) {
    uintptr_t page_start = (uintptr_t)target & ~(4096 - 1);
    mprotect((void*)page_start, 4096, PROT_READ | PROT_WRITE | PROT_EXEC);
    uint32_t* p = (uint32_t*)target;
    p[0] = 0xE51FF004; 
    p[1] = (uint32_t)replace;
    mprotect((void*)page_start, 4096, PROT_READ | PROT_EXEC);
    __builtin___clear_cache((char*)target, (char*)target + 8);
}

void* hook_thread(void*) {
    sleep(5); 
    
    // Tạo file test bằng fopen để chắc chắn có quyền ghi
    FILE* f = fopen("/sdcard/menu_test.txt", "w");
    if (f) {
        fprintf(f, "Menu Da Load Thanh Cong!\n");
        fclose(f);
    }
    
    // Lấy địa chỉ hàm eglSwapBuffers
    void* handle = dlopen("libEGL.so", RTLD_NOW | RTLD_GLOBAL);
    if (handle) {
        void* addr = dlsym(handle, "eglSwapBuffers");
        if (addr) {
            orig_eglSwapBuffers = (eglSwapBuffers_t)addr;
            do_hook(addr, (void*)hook_eglSwapBuffers);
            LOGI("Hook thanh cong!");
        }
    }
    return nullptr;
}

__attribute__((constructor))
void lib_main() {
    pthread_t t;
    pthread_create(&t, nullptr, hook_thread, nullptr);
}
