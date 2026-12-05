#include <jni.h>
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <android/log.h>
#include <pthread.h>
#include <unistd.h>
#include <cstdint>
#include <sys/mman.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "MenuMod", __VA_ARGS__)

typedef EGLBoolean (*eglSwapBuffers_t)(EGLDisplay, EGLSurface);
static eglSwapBuffers_t orig_eglSwapBuffers = nullptr;
static bool g_init = false;
static int g_width = 0, g_height = 0;

void DrawESP() {
    // Lưu lại ma trận cũ để không làm hỏng hình ảnh game
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrthof(0, g_width, g_height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);

    // Vẽ khung đỏ
    glLineWidth(3.0f);
    glColor4f(1.0f, 0.0f, 0.0f, 1.0f);
    
    float cx = g_width / 2.0f;
    float cy = g_height / 2.0f;
    float size = 100.0f;

    GLfloat vertices[] = {
        cx - size, cy - size,
        cx + size, cy - size,
        cx + size, cy + size,
        cx - size, cy + size
    };

    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, vertices);
    glDrawArrays(GL_LINE_LOOP, 0, 4);
    glDisableClientState(GL_VERTEX_ARRAY);

    // Khôi phục lại ma trận
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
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
    // Mở khoá bộ nhớ
    mprotect((void*)page_start, 4096, PROT_READ | PROT_WRITE | PROT_EXEC);
    
    uint32_t* p = (uint32_t*)target;
    p[0] = 0xE51FF004; // LDR PC, [PC, #-4]
    p[1] = (uint32_t)replace;
    
    // Khoá lại bộ nhớ
    mprotect((void*)page_start, 4096, PROT_READ | PROT_EXEC);
    __builtin___clear_cache((char*)target, (char*)target + 8);
}

void* hook_thread(void*) {
    sleep(5); // Đợi 5s cho game load xong
    void* addr = (void*)eglSwapBuffers; // Lấy trực tiếp địa chỉ, không dùng dlopen
    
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
