#include <jni.h>
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <android/log.h>
#include <pthread.h>
#include <unistd.h>
#include <dlfcn.h>
#include <cstdint>
#include <sys/mman.h>
#include <cstdlib>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "MenuMod", __VA_ARGS__)

typedef EGLBoolean (*eglSwapBuffers_t)(EGLDisplay, EGLSurface);
static eglSwapBuffers_t orig_eglSwapBuffers = nullptr;
static bool g_init = false;
static int g_width = 0, g_height = 0;

void DrawESP() {
    // Lệnh test: Xóa sạch màn hình thành màu đỏ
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
    p[0] = 0xE51FF004; // LDR PC, [PC, #-4]
    p[1] = (uint32_t)replace;
    
    mprotect((void*)page_start, 4096, PROT_READ | PROT_EXEC);
    __builtin___clear_cache((char*)target, (char*)target + 8);
}

void* hook_thread(void*) {
    // Tạo file test xem .so có load không
    system("echo 'Menu Loaded' > /sdcard/menu_test.txt");
    
    sleep(5); 
    
    // Tìm địa chỉ chuẩn xác của eglSwapBuffers
    void* addr = dlsym(RTLD_DEFAULT, "eglSwapBuffers");
    if (!addr) {
        void* handle = dlopen("libEGL.so", RTLD_NOW | RTLD_GLOBAL);
        if (handle) {
            addr = dlsym(handle, "eglSwapBuffers");
        }
    }
    
    if (addr) {
        orig_eglSwapBuffers = (eglSwapBuffers_t)addr;
        do_hook(addr, (void*)hook_eglSwapBuffers);
        LOGI("Hook thành công!");
    } else {
        LOGI("Không tìm thấy eglSwapBuffers");
    }
    return nullptr;
}

__attribute__((constructor))
void lib_main() {
    pthread_t t;
    pthread_create(&t, nullptr, hook_thread, nullptr);
}
