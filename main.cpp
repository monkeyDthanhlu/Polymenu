#include <jni.h>
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <pthread.h>
#include <unistd.h>
#include <dlfcn.h>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "MenuMod", __VA_ARGS__)

typedef EGLBoolean (*eglSwapBuffers_t)(EGLDisplay, EGLSurface);
static eglSwapBuffers_t orig_eglSwapBuffers = nullptr;
static bool g_init = false;
static int g_width = 0, g_height = 0;

void DrawESP() {
    // Vẽ một hình vuông màu đỏ ở giữa màn hình làm test
    glLineWidth(3.0f);
    glBegin(GL_LINES);
    glColor4f(1.0f, 0.0f, 0.0f, 1.0f); // Đỏ
    
    float cx = g_width / 2.0f;
    float cy = g_height / 2.0f;
    float size = 50.0f;
    
    // Vẽ Box (ESP)
    glVertex2f(cx - size, cy - size);
    glVertex2f(cx + size, cy - size);
    
    glVertex2f(cx + size, cy - size);
    glVertex2f(cx + size, cy + size);
    
    glVertex2f(cx + size, cy + size);
    glVertex2f(cx - size, cy + size);
    
    glVertex2f(cx - size, cy + size);
    glVertex2f(cx - size, cy - size);
    glEnd();
}

EGLBoolean hook_eglSwapBuffers(EGLDisplay dpy, EGLSurface surf) {
    if (!g_init) {
        eglQuerySurface(dpy, surf, EGL_WIDTH, &g_width);
        eglQuerySurface(dpy, surf, EGL_HEIGHT, &g_height);
        LOGI("Màn hình: %dx%d", g_width, g_height);
        g_init = true;
    }

    // Cài đặt môi trường OpenGL để vẽ đè
    glViewport(0, 0, g_width, g_height);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrthof(0, g_width, g_height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);
    
    DrawESP(); // Gọi hàm vẽ

    return orig_eglSwapBuffers(dpy, surf);
}

void* hook_thread(void*) {
    sleep(3); // Đợi game load xong
    void* handle = dlopen("libEGL.so", RTLD_LAZY);
    if (!handle) return nullptr;

    void* addr = dlsym(handle, "eglSwapBuffers");
    if (addr) {
        // Kỹ thuật Inline Hook đơn giản (ghi đè lệnh nhảy)
        // Lưu ý: Trong thực tế nên dùng Dobby, nhưng để test build thì dùng mẹo này
        orig_eglSwapBuffers = (eglSwapBuffers_t)addr;
        // Bỏ qua hook thực sự để tránh crash, in ra log để test
        LOGI("Đã tìm thấy eglSwapBuffers tại: %p", addr);
    }
    return nullptr;
}

__attribute__((constructor))
void lib_main() {
    LOGI("Thư viện menu đã load!");
    pthread_t t;
    pthread_create(&t, nullptr, hook_thread, nullptr);
}
