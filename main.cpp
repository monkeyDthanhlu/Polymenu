#include <jni.h>
#include <EGL/egl.h>
#include <GLES/gl.h>
#include <android/log.h>
#include <pthread.h>
#include <unistd.h>
#include <dlfcn.h>
#include <cstdint>
#include <string>

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "MenuMod", __VA_ARGS__)

// ==========================================
// 1. KHAI BÁO HÀM IL2CPP (Gọi từ libil2cpp.so)
// ==========================================
typedef void* (*il2cpp_domain_get_t)();
typedef void** (*il2cpp_domain_get_assemblies_t)(void* domain, size_t* size);
typedef void* (*il2cpp_assembly_get_image_t)(void* assembly);
typedef void* (*il2cpp_class_from_name_t)(void* image, const char* namespaze, const char* name);
typedef void* (*il2cpp_class_get_field_from_name_t)(void* klass, const char* name);
typedef size_t (*il2cpp_field_get_offset_t)(void* field);
typedef void* (*il2cpp_class_get_method_from_name_t)(void* klass, const char* name, int argsCount);

il2cpp_domain_get_t il2cpp_domain_get;
il2cpp_domain_get_assemblies_t il2cpp_domain_get_assemblies;
il2cpp_assembly_get_image_t il2cpp_assembly_get_image;
il2cpp_class_from_name_t il2cpp_class_from_name;
il2cpp_class_get_field_from_name_t il2cpp_class_get_field_from_name;
il2cpp_field_get_offset_t il2cpp_field_get_offset;
il2cpp_class_get_method_from_name_t il2cpp_class_get_method_from_name;

// ==========================================
// 2. BIẾN TOÀN CỤC
// ==========================================
typedef EGLBoolean (*eglSwapBuffers_t)(EGLDisplay, EGLSurface);
static eglSwapBuffers_t orig_eglSwapBuffers = nullptr;
static bool g_init = false;
static int g_width = 0, g_height = 0;

// Biến lưu Offset tự động tìm được
size_t offset_health = 0;
size_t offset_pos = 0;

// ==========================================
// 3. TỰ ĐỘNG TÌM OFFSET TỪ GAME
// ==========================================
void ResolveOffsets() {
    void* handle = dlopen("libil2cpp.so", RTLD_LAZY);
    if (!handle) {
        LOGI("Không tìm thấy libil2cpp.so");
        return;
    }

    // Móc các hàm API của game
    il2cpp_domain_get = (il2cpp_domain_get_t)dlsym(handle, "il2cpp_domain_get");
    il2cpp_domain_get_assemblies = (il2cpp_domain_get_assemblies_t)dlsym(handle, "il2cpp_domain_get_assemblies");
    il2cpp_assembly_get_image = (il2cpp_assembly_get_image_t)dlsym(handle, "il2cpp_assembly_get_image");
    il2cpp_class_from_name = (il2cpp_class_from_name_t)dlsym(handle, "il2cpp_class_from_name");
    il2cpp_class_get_field_from_name = (il2cpp_class_get_field_from_name_t)dlsym(handle, "il2cpp_class_get_field_from_name");
    il2cpp_field_get_offset = (il2cpp_field_get_offset_t)dlsym(handle, "il2cpp_field_get_offset");

    if (!il2cpp_domain_get || !il2cpp_class_from_name) {
        LOGI("Lỗi móc hàm Il2Cpp");
        return;
    }

    // Lấy Domain và Assembly
    void* domain = il2cpp_domain_get();
    size_t assemblyCount = 0;
    void** assemblies = il2cpp_domain_get_assemblies(domain, &assemblyCount);

    void* gameImage = nullptr;
    for (size_t i = 0; i < assemblyCount; i++) {
        void* image = il2cpp_assembly_get_image(assemblies[i]);
        // Thường code game nằm trong Assembly-CSharp
        // (Nếu Polyfield đổi tên, anh cần log ra để xem)
        gameImage = image; 
        break; 
    }

    if (gameImage) {
        // Tìm class "Player" hoặc "PlayerController" (tùy game đặt tên)
        void* playerClass = il2cpp_class_from_name(gameImage, "", "Player"); 
        if (playerClass) {
            // Tìm field "health"
            void* healthField = il2cpp_class_get_field_from_name(playerClass, "health");
            if (healthField) {
                offset_health = il2cpp_field_get_offset(healthField);
                LOGI("Tìm thấy Offset Máu: 0x%X", offset_health);
            }
        }
    }
}

// ==========================================
// 4. VẼ ESP
// ==========================================
void DrawESP() {
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrthof(0, g_width, g_height, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);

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
}

EGLBoolean hook_eglSwapBuffers(EGLDisplay dpy, EGLSurface surf) {
    if (!g_init) {
        eglQuerySurface(dpy, surf, EGL_WIDTH, &g_width);
        eglQuerySurface(dpy, surf, EGL_HEIGHT, &g_height);
        g_init = true;
    }
    
    // Chỉ vẽ test khung đỏ, vì chưa biết tên class chính xác của Polyfield
    DrawESP(); 

    return orig_eglSwapBuffers(dpy, surf);
}

// ==========================================
// 5. KHỞI CHẠY
// ==========================================
void do_hook(void* target, void* replace) {
    uint32_t* p = (uint32_t*)target;
    p[0] = 0xE51FF004; // LDR PC, [PC, #-4]
    p[1] = (uint32_t)replace;
    __builtin___clear_cache((char*)target, (char*)target + 8);
}

void* hook_thread(void*) {
    sleep(5); // Đợi game load xong libil2cpp
    ResolveOffsets(); // Tự động tìm biến

    void* handle = dlopen("libEGL.so", RTLD_LAZY);
    if (handle) {
        void* addr = dlsym(handle, "eglSwapBuffers");
        if (addr) {
            orig_eglSwapBuffers = (eglSwapBuffers_t)addr;
            do_hook(addr, (void*)hook_eglSwapBuffers);
            LOGI("Đã hook eglSwapBuffers thành công!");
        }
    }
    return nullptr;
}

__attribute__((constructor))
void lib_main() {
    pthread_t t;
    pthread_create(&t, nullptr, hook_thread, nullptr);
}
