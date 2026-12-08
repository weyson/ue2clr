// NativeBridge.cpp
// C# → C++ 方向桥接实现（基于 UE 反射）。

#include "NativeBridge.h"
#include "Ue2clrLog.h"
#include "ManagedActorBridge.h"
#include "LifecycleCallbacks.h"
#include "UObject/UnrealType.h"
#include "UObject/Class.h"

// ---- 对象注册表：handle -> UObject* ----
static TMap<int32, UObject*> GManagedObjects;

extern "C"
{
    void* ue2clr_native_find_object(int32 objHandle)
    {
        if (UObject** Found = GManagedObjects.Find(objHandle))
        {
            return *Found;
        }
        return nullptr;
    }

    // 供 AManagedActor 注册/注销实例
    // 注意：头文件中形参为 void*；extern "C" 下声明与定义的类型必须完全一致
    void ue2clr_native_register_object(int32 objHandle, void* obj)
    {
        if (obj)
        {
            GManagedObjects.Add(objHandle, static_cast<UObject*>(obj));
        }
    }

    void ue2clr_native_unregister_object(int32 objHandle)
    {
        GManagedObjects.Remove(objHandle);
    }

    // ---- float 属性 ----
    float ue2clr_native_get_float(void* objPtr, const char* propName)
    {
        UObject* Obj = static_cast<UObject*>(objPtr);
        if (!Obj || !propName) return 0.0f;

        if (FFloatProperty* Prop = FindField<FFloatProperty>(Obj->GetClass(), UTF8_TO_TCHAR(propName)))
        {
            return Prop->GetPropertyValue_InContainer(Obj);
        }
        UE_LOG(LogUe2clr, Warning, TEXT("ue2clr: get_float property not found: %s"), UTF8_TO_TCHAR(propName));
        return 0.0f;
    }

    void ue2clr_native_set_float(void* objPtr, const char* propName, float value)
    {
        UObject* Obj = static_cast<UObject*>(objPtr);
        if (!Obj || !propName) return;

        if (FFloatProperty* Prop = FindField<FFloatProperty>(Obj->GetClass(), UTF8_TO_TCHAR(propName)))
        {
            Prop->SetPropertyValue_InContainer(Obj, value);
        }
    }

    // ---- int32 属性 ----
    int32 ue2clr_native_get_int(void* objPtr, const char* propName)
    {
        UObject* Obj = static_cast<UObject*>(objPtr);
        if (!Obj || !propName) return 0;

        if (FIntProperty* Prop = FindField<FIntProperty>(Obj->GetClass(), UTF8_TO_TCHAR(propName)))
        {
            return Prop->GetPropertyValue_InContainer(Obj);
        }
        return 0;
    }

    void ue2clr_native_set_int(void* objPtr, const char* propName, int32 value)
    {
        UObject* Obj = static_cast<UObject*>(objPtr);
        if (!Obj || !propName) return;

        if (FIntProperty* Prop = FindField<FIntProperty>(Obj->GetClass(), UTF8_TO_TCHAR(propName)))
        {
            Prop->SetPropertyValue_InContainer(Obj, value);
        }
    }

    // ---- bool 属性 ----
    bool ue2clr_native_get_bool(void* objPtr, const char* propName)
    {
        UObject* Obj = static_cast<UObject*>(objPtr);
        if (!Obj || !propName) return false;

        if (FBoolProperty* Prop = FindField<FBoolProperty>(Obj->GetClass(), UTF8_TO_TCHAR(propName)))
        {
            return Prop->GetPropertyValue_InContainer(Obj);
        }
        return false;
    }

    void ue2clr_native_set_bool(void* objPtr, const char* propName, bool value)
    {
        UObject* Obj = static_cast<UObject*>(objPtr);
        if (!Obj || !propName) return;

        if (FBoolProperty* Prop = FindField<FBoolProperty>(Obj->GetClass(), UTF8_TO_TCHAR(propName)))
        {
            Prop->SetPropertyValue_InContainer(Obj, value);
        }
    }

    // ---- 函数调用（简化：单 float 参数）----
    float ue2clr_native_invoke_float(void* objPtr, const char* funcName, float floatArg)
    {
        UObject* Obj = static_cast<UObject*>(objPtr);
        if (!Obj || !funcName) return 0.0f;

        UFunction* Func = Obj->FindFunction(UTF8_TO_TCHAR(funcName));
        if (!Func)
        {
            UE_LOG(LogUe2clr, Warning, TEXT("ue2clr: function not found: %s"), UTF8_TO_TCHAR(funcName));
            return 0.0f;
        }

        // M3.2 简化堆栈：假定函数签名为 float Func(float)
        struct
        {
            float Arg;
            float Return;
        } Params{ floatArg, 0.0f };

        Obj->ProcessEvent(Func, &Params);
        return Params.Return;
    }

    // ---- 引擎钩子：C++/蓝图 → C# 托管方法转发 ----
    float ue2clr_native_call_managed(int32 objHandle, const char* funcName, float floatArg)
    {
        if (!ue2clr::OnInvokeFunction)
        {
            UE_LOG(LogUe2clr, Warning, TEXT("ue2clr: OnInvokeFunction not bound, drop call %s"),
                UTF8_TO_TCHAR(funcName ? funcName : ""));
            return 0.0f;
        }
        return ue2clr::OnInvokeFunction(objHandle, funcName, floatArg);
    }

    void ue2clr_native_log(const char* message)
    {
        UE_LOG(LogUe2clr, Log, TEXT("[ue2clr.Native] %s"), UTF8_TO_TCHAR(message));
    }
}
