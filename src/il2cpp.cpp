#include "il2cpp.h"

namespace il {
#define X(ret, name, args) ret (*name) args;
IL2CPP_API(X)
#undef X

bool Load() {
    HMODULE ga = GetModuleHandleW(L"GameAssembly.dll");
    if (!ga) return false;
    static bool tried, ok; if (tried) return ok;
    tried = true; ok = true;
#define X(ret, name, args) name = (ret (*) args)GetProcAddress(ga, "il2cpp_" #name); if (!name) { Log("ERROR the game has no il2cpp_" #name); ok = false; }
    IL2CPP_API(X)
#undef X
    return ok;
}

static std::vector<Il2CppImage*>& Images() {
    static std::vector<Il2CppImage*> v;
    if (v.empty()) { size_t n = 0; auto a = domain_get_assemblies(domain_get(), &n); for (size_t i = 0; i < n; i++) v.push_back(assembly_get_image(a[i])); }
    return v;
}
Il2CppClass* Class(const char* ns, const char* name) {
    static std::map<std::string, Il2CppClass*> cache;
    std::string key = std::string(ns) + "." + name;
    auto it = cache.find(key); if (it != cache.end()) return it->second;
    std::string n = name, inner; size_t slash = n.find('/'); if (slash != std::string::npos) { inner = n.substr(slash + 1); n = n.substr(0, slash); }
    Il2CppClass* k = nullptr;
    for (auto im : Images()) if ((k = class_from_name(im, ns, n.c_str()))) break;
    if (k && !inner.empty()) {
        void* i = nullptr; Il2CppClass* found = nullptr;
        while (Il2CppClass* c = class_get_nested_types(k, &i)) if (inner == class_get_name(c)) { found = c; break; }
        k = found;
    }
    if (!k) Log("ERROR no class " + key);
    return cache[key] = k;
}
MethodInfo* Method(Il2CppClass* k, const char* name, int args) {
    static std::map<std::pair<Il2CppClass*, std::string>, MethodInfo*> cache;
    if (!k) return nullptr;
    auto key = std::make_pair(k, std::string(name) + "/" + std::to_string(args));
    auto it = cache.find(key); if (it != cache.end()) return it->second;
    MethodInfo* m = nullptr;
    for (Il2CppClass* c = k; c && !m; c = class_get_parent(c)) m = class_get_method_from_name(c, name, args);
    return cache[key] = m;
}
MethodInfo* MethodT(Il2CppClass* k, const char* name, std::vector<const char*> types) {
    for (Il2CppClass* c = k; c; c = class_get_parent(c)) {
        void* i = nullptr;
        while (MethodInfo* m = class_get_methods(c, &i)) {
            if (strcmp(method_get_name(m), name) || method_get_param_count(m) != types.size()) continue;
            bool same = true;
            for (unsigned p = 0; p < types.size() && same; p++) { char* t = type_get_name(method_get_param(m, p)); same = t && !strcmp(t, types[p]); if (t) free(t); }
            if (same) return m;
        }
    }
    Log(std::string("ERROR no method ") + name); return nullptr;
}
FieldInfo* Field(Il2CppClass* k, const char* name) {
    static std::map<std::pair<Il2CppClass*, std::string>, FieldInfo*> cache;
    if (!k) return nullptr;
    auto key = std::make_pair(k, std::string(name));
    auto it = cache.find(key); if (it != cache.end()) return it->second;
    FieldInfo* f = nullptr;
    for (Il2CppClass* c = k; c && !f; c = class_get_parent(c)) f = class_get_field_from_name(c, name);
    return cache[key] = f;
}
std::string ClassName(Il2CppClass* k) {
    if (!k) return "";
    std::string n = class_get_name(k);
    if (Il2CppClass* d = class_get_declaring_type(k)) return ClassName(d) + "/" + n;
    const char* ns = class_get_namespace(k);
    return ns && *ns ? std::string(ns) + "." + n : n;
}
static Il2CppClass* ClassOf(Il2CppObject* o) { __try { return o ? object_get_class(o) : nullptr; } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; } }
std::string ClassName(Il2CppObject* o) { return ClassName(ClassOf(o)); }
bool IsA(Il2CppObject* o, Il2CppClass* k) { Il2CppClass* c = ClassOf(o); return c && k && class_is_assignable_from(k, c); }

static Il2CppObject* RawInvoke(MethodInfo* m, void* self, void** args, Il2CppObject** exc, DWORD* code) {
    __try { return runtime_invoke(m, self, args, exc); }
    __except (*code = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) { return nullptr; }
}
bool callFailed;
Il2CppObject* Call(MethodInfo* m, void* self, void** args) {
    callFailed = true; if (!m) return nullptr;
    static std::set<MethodInfo*> broken; if (!broken.empty() && broken.count(m)) return nullptr;   // it crashed before
    Il2CppObject* exc = nullptr; DWORD code = 0;
    Il2CppObject* r = RawInvoke(m, self, args, &exc, &code);
    if (code) broken.insert(m);
    if (code || exc) {
        static std::map<MethodInfo*, int> seen;
        if (seen[m]++ < 2) {
            std::string what = code ? Fmt("access violation %08X", code) : "exception " + ClassName(ClassOf(exc));
            if (exc) { MethodInfo* g = Method(ClassOf(exc), "get_Message", 0); Il2CppObject* e2 = nullptr; DWORD c2 = 0; if (g) what += ": " + Str(RawInvoke(g, exc, nullptr, &e2, &c2)); }
            Log(Fmt("CALL %s failed: %s", method_get_name(m), what.c_str()));
        }
        return nullptr;
    }
    callFailed = false; return r;
}
Il2CppObject* CallName(Il2CppObject* self, const char* name, std::vector<void*> args) {
    MethodInfo* m = Method(ClassOf(self), name, (int)args.size());
    return m ? Call(m, self, args.empty() ? nullptr : args.data()) : nullptr;
}
static int CopyStr(Il2CppString* s, wchar_t* out, int cap) {
    __try { int n = string_length(s); if (n > cap) n = cap; if (n < 0) n = 0; memcpy(out, string_chars(s), n * 2); return n; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
std::string Str(Il2CppString* s) {
    if (!s) return "";
    static thread_local wchar_t b[8192]; int n = CopyStr(s, b, 8192);
    return Utf8(std::wstring(b, n));
}
std::string CallStr(Il2CppObject* self, const char* name) { return Str(CallName(self, name)); }
static bool Peek(void* at, void* out, size_t n) { __try { memcpy(out, at, n); return true; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; } }
bool CallBool(Il2CppObject* self, const char* name, bool fb) { Il2CppObject* r = CallName(self, name); BYTE v; return r && Peek((char*)r + 16, &v, 1) ? v != 0 : fb; }
int CallInt(Il2CppObject* self, const char* name, int fb) { Il2CppObject* r = CallName(self, name); int v; return r && Peek((char*)r + 16, &v, 4) ? v : fb; }
float CallFloat(Il2CppObject* self, const char* name, float fb) { Il2CppObject* r = CallName(self, name); float v; return r && Peek((char*)r + 16, &v, 4) ? v : fb; }
void* FieldPtr(Il2CppObject* o, const char* field) {
    FieldInfo* f = Field(ClassOf(o), field);
    return f ? (char*)o + field_get_offset(f) : nullptr;
}
void* Ref(Il2CppObject* o, const char* field) { void* p = FieldPtr(o, field); void* v = nullptr; return p && Peek(p, &v, 8) ? v : nullptr; }
bool Bool(Il2CppObject* o, const char* field, bool fb) { void* p = FieldPtr(o, field); BYTE v; return p && Peek(p, &v, 1) ? v != 0 : fb; }
int Int(Il2CppObject* o, const char* field, int fb) { void* p = FieldPtr(o, field); int v; return p && Peek(p, &v, 4) ? v : fb; }
float Float(Il2CppObject* o, const char* field, float fb) { void* p = FieldPtr(o, field); float v; return p && Peek(p, &v, 4) ? v : fb; }
void* StaticRef(Il2CppClass* k, const char* field) {
    FieldInfo* f = Field(k, field); if (!f) return nullptr;
    runtime_class_init(k); void* v = nullptr; field_static_get_value(f, &v); return v;
}
std::vector<Il2CppObject*> Array(Il2CppObject* arr) {
    std::vector<Il2CppObject*> v; if (!arr) return v;
    auto a = (Il2CppArray*)arr; size_t n = 0; if (!Peek(&a->length, &n, 8) || n > 200000) return v;
    v.resize(n); if (n && !Peek(a->data, v.data(), n * 8)) v.clear();
    return v;
}
std::vector<Il2CppObject*> List(Il2CppObject* list) {
    int n = Int(list, "_size"); auto v = Array(Ref(list, "_items"));
    if (n >= 0 && n < (int)v.size()) v.resize(n); return v;
}

// ---------- development: types.txt ----------
static std::string TypeName(const Il2CppType* t) { char* s = t ? type_get_name(t) : nullptr; std::string r = s ? s : "?"; if (s) free(s); return r; }
static void DumpClass(Il2CppClass* k, std::string& out) {
    out += (class_is_enum(k) ? "enum " : "class ") + ClassName(k);
    if (Il2CppClass* p = class_get_parent(k)) out += " : " + ClassName(p);
    void* i = nullptr; while (Il2CppClass* f = class_get_interfaces(k, &i)) out += ", " + ClassName(f);
    out += "\n";
    i = nullptr; while (FieldInfo* f = class_get_fields(k, &i)) {
        int fl = field_get_flags(f);
        out += Fmt("  %s%s %s; // %X\n", fl & 0x40 ? "const " : fl & 0x10 ? "static " : "", TypeName(field_get_type(f)).c_str(), field_get_name(f), (unsigned)field_get_offset(f));
    }
    i = nullptr; while (MethodInfo* m = class_get_methods(k, &i)) {
        unsigned ifl = 0, fl = method_get_flags(m, &ifl); std::string a;
        for (unsigned p = 0; p < method_get_param_count(m); p++) a += (p ? ", " : "") + TypeName(method_get_param(m, p)) + " " + method_get_param_name(m, p);
        void* addr = nullptr; Peek(m, &addr, 8);
        out += Fmt("  %s%s%s %s(", fl & 0x10 ? "static " : "", fl & 0x40 ? "virtual " : "", TypeName(method_get_return_type(m)).c_str(), method_get_name(m)) + a +
               Fmt(") // %llX\n", addr ? (unsigned long long)((char*)addr - (char*)GetModuleHandleW(L"GameAssembly.dll")) : 0ull);
    }
}
static bool SafeDumpClass(Il2CppClass* k, std::string& out);
static int DumpFilter(DWORD) { return EXCEPTION_EXECUTE_HANDLER; }
static bool SafeDumpClass(Il2CppClass* k, std::string& out) { __try { DumpClass(k, out); return true; } __except (DumpFilter(GetExceptionCode())) { return false; } }
void DumpTypes() {
    HANDLE f = CreateFileW((dataDir + L"types.txt").c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return;
    int classes = 0; DWORD w;
    for (auto im : Images()) {
        std::string out = std::string("\n==== ") + image_get_name(im) + "\n"; size_t n = image_get_class_count(im);
        for (size_t c = 0; c < n; c++) { Il2CppClass* k = image_get_class(im, c); if (!k) continue; SafeDumpClass(k, out); classes++; }
        WriteFile(f, out.data(), (DWORD)out.size(), &w, nullptr);
    }
    CloseHandle(f); Log(Fmt("TYPES %d classes written to types.txt", classes));
}
}
