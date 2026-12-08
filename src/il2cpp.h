// The game's own IL2CPP API (exported by GameAssembly.dll), with small helpers. Nothing here depends on the game's
// metadata version: classes, fields and methods are found by name at run time.
#pragma once
#include "common.h"

typedef void Il2CppObject, Il2CppString;
struct Il2CppClass; struct MethodInfo; struct FieldInfo; struct Il2CppType; struct Il2CppImage; struct Il2CppAssembly; struct Il2CppDomain;
struct Il2CppArray { void* klass; void* monitor; void* bounds; size_t length; void* data[1]; };

namespace il {
#define IL2CPP_API(X) \
    X(Il2CppDomain*, domain_get, ()) \
    X(const Il2CppAssembly**, domain_get_assemblies, (Il2CppDomain*, size_t*)) \
    X(Il2CppImage*, assembly_get_image, (const Il2CppAssembly*)) \
    X(const char*, image_get_name, (Il2CppImage*)) \
    X(size_t, image_get_class_count, (Il2CppImage*)) \
    X(Il2CppClass*, image_get_class, (Il2CppImage*, size_t)) \
    X(Il2CppClass*, class_from_name, (Il2CppImage*, const char*, const char*)) \
    X(const char*, class_get_name, (Il2CppClass*)) \
    X(const char*, class_get_namespace, (Il2CppClass*)) \
    X(Il2CppClass*, class_get_parent, (Il2CppClass*)) \
    X(Il2CppClass*, class_get_declaring_type, (Il2CppClass*)) \
    X(Il2CppClass*, class_get_interfaces, (Il2CppClass*, void**)) \
    X(Il2CppClass*, class_get_nested_types, (Il2CppClass*, void**)) \
    X(FieldInfo*, class_get_fields, (Il2CppClass*, void**)) \
    X(MethodInfo*, class_get_methods, (Il2CppClass*, void**)) \
    X(FieldInfo*, class_get_field_from_name, (Il2CppClass*, const char*)) \
    X(MethodInfo*, class_get_method_from_name, (Il2CppClass*, const char*, int)) \
    X(Il2CppType*, class_get_type, (Il2CppClass*)) \
    X(Il2CppClass*, class_from_type, (const Il2CppType*)) \
    X(bool, class_is_enum, (Il2CppClass*)) \
    X(bool, class_is_valuetype, (Il2CppClass*)) \
    X(bool, class_is_assignable_from, (Il2CppClass*, Il2CppClass*)) \
    X(bool, class_is_subclass_of, (Il2CppClass*, Il2CppClass*, bool)) \
    X(const char*, field_get_name, (FieldInfo*)) \
    X(int, field_get_flags, (FieldInfo*)) \
    X(size_t, field_get_offset, (FieldInfo*)) \
    X(const Il2CppType*, field_get_type, (FieldInfo*)) \
    X(void, field_static_get_value, (FieldInfo*, void*)) \
    X(const char*, method_get_name, (MethodInfo*)) \
    X(unsigned, method_get_flags, (MethodInfo*, unsigned*)) \
    X(unsigned, method_get_param_count, (MethodInfo*)) \
    X(const Il2CppType*, method_get_param, (MethodInfo*, unsigned)) \
    X(const char*, method_get_param_name, (MethodInfo*, unsigned)) \
    X(const Il2CppType*, method_get_return_type, (MethodInfo*)) \
    X(char*, type_get_name, (const Il2CppType*)) \
    X(Il2CppObject*, type_get_object, (const Il2CppType*)) \
    X(Il2CppClass*, object_get_class, (Il2CppObject*)) \
    X(void*, object_unbox, (Il2CppObject*)) \
    X(Il2CppObject*, object_new, (Il2CppClass*)) \
    X(MethodInfo*, object_get_virtual_method, (Il2CppObject*, MethodInfo*)) \
    X(Il2CppObject*, runtime_invoke, (MethodInfo*, void*, void**, Il2CppObject**)) \
    X(void, runtime_class_init, (Il2CppClass*)) \
    X(Il2CppString*, string_new, (const char*)) \
    X(int, string_length, (Il2CppString*)) \
    X(wchar_t*, string_chars, (Il2CppString*)) \
    X(void*, thread_attach, (Il2CppDomain*)) \
    X(void*, thread_current, ()) \
    X(Il2CppArray*, array_new, (Il2CppClass*, size_t)) \
    X(void, gc_wbarrier_set_field, (Il2CppObject*, void**, void*)) \
    X(void*, gchandle_new, (Il2CppObject*, bool)) \
    X(void, gchandle_free, (void*)) \
    X(void, free, (void*))
#define X(ret, name, args) extern ret (*name) args;
IL2CPP_API(X)
#undef X

bool Load();                                                       // resolves the API; false until GameAssembly.dll is there
Il2CppClass* Class(const char* ns, const char* name);              // any assembly; "Outer/Inner" for a nested one; cached
MethodInfo* Method(Il2CppClass* k, const char* name, int args);    // with the parents; cached
MethodInfo* MethodT(Il2CppClass* k, const char* name, std::vector<const char*> types);   // by parameter types, when a name has overloads
FieldInfo* Field(Il2CppClass* k, const char* name);                // with the parents; cached
std::string ClassName(Il2CppClass* k);                             // "Namespace.Name"
std::string ClassName(Il2CppObject* o);
bool IsA(Il2CppObject* o, Il2CppClass* k);
// Calls. A thrown managed exception or a bad pointer gives nullptr/0 and is logged (once per method).
Il2CppObject* Call(MethodInfo* m, void* self, void** args = nullptr);
    extern bool callFailed;   // the last Call did not run to its end
Il2CppObject* CallName(Il2CppObject* self, const char* name, std::vector<void*> args = {});   // virtual
std::string Str(Il2CppString* s);
std::string CallStr(Il2CppObject* self, const char* name);
bool CallBool(Il2CppObject* self, const char* name, bool fallback = false);
int CallInt(Il2CppObject* self, const char* name, int fallback = 0);
float CallFloat(Il2CppObject* self, const char* name, float fallback = 0);
// Instance fields by name
void* Ref(Il2CppObject* o, const char* field);
bool Bool(Il2CppObject* o, const char* field, bool fallback = false);
int Int(Il2CppObject* o, const char* field, int fallback = 0);
float Float(Il2CppObject* o, const char* field, float fallback = 0);
void* FieldPtr(Il2CppObject* o, const char* field);
void* StaticRef(Il2CppClass* k, const char* field);
std::vector<Il2CppObject*> Array(Il2CppObject* arr);               // a managed T[] of references
std::vector<Il2CppObject*> List(Il2CppObject* list);               // a List<T> of references
void DumpTypes();                                                  // every class to types.txt (development)
}
