using System;
using System.Collections.Generic;
using System.Text.Json.Serialization;

namespace BindingGenerator;

/// <summary>UE 反射数据顶层结构</summary>
public class ReflectionData
{
    [JsonPropertyName("version")]
    public string Version { get; set; } = "1.0";

    [JsonPropertyName("classes")]
    public List<ClassInfo> Classes { get; set; } = new();

    [JsonPropertyName("enums")]
    public List<EnumInfo> Enums { get; set; } = new();

    [JsonPropertyName("structs")]
    public List<StructInfo> Structs { get; set; } = new();
}

public class ClassInfo
{
    [JsonPropertyName("name")]
    public string Name { get; set; } = "";

    [JsonPropertyName("namespace")]
    public string Namespace { get; set; } = "";

    [JsonPropertyName("baseClass")]
    public string BaseClass { get; set; } = "";

    [JsonPropertyName("isBlueprintType")]
    public bool IsBlueprintType { get; set; }

    [JsonPropertyName("properties")]
    public List<PropertyInfo> Properties { get; set; } = new();

    [JsonPropertyName("functions")]
    public List<FunctionInfo> Functions { get; set; } = new();
}

public class PropertyInfo
{
    [JsonPropertyName("name")]
    public string Name { get; set; } = "";

    [JsonPropertyName("type")]
    public string Type { get; set; } = "";

    [JsonPropertyName("isEditable")]
    public bool IsEditable { get; set; }

    [JsonPropertyName("isReadWrite")]
    public bool IsReadWrite { get; set; } = true;

    [JsonPropertyName("replication")]
    public bool Replication { get; set; }
}

public class FunctionInfo
{
    [JsonPropertyName("name")]
    public string Name { get; set; } = "";

    [JsonPropertyName("returnType")]
    public string ReturnType { get; set; } = "void";

    [JsonPropertyName("params")]
    public List<ParamInfo> Params { get; set; } = new();

    [JsonPropertyName("isBlueprintCallable")]
    public bool IsBlueprintCallable { get; set; }

    [JsonPropertyName("isVirtual")]
    public bool IsVirtual { get; set; }

    /// <summary>
    /// 函数方向/角色：
    ///  - "hook"：引擎钩子 —— C# 实现、蓝图/C++ 可调用（默认空实现，派生类覆写）。
    ///  - "call"：引擎调用 —— C# 通过反射调用引擎侧 UFunction（默认值）。
    /// 两者分开生成，避免蓝图回调 C# 与 C# 调引擎形成环路。
    /// </summary>
    [JsonPropertyName("role")]
    public string Role { get; set; } = "call";

    /// <summary>是否为引擎钩子（引擎 → C#）</summary>
    [JsonIgnore]
    public bool IsHook => string.Equals(Role, "hook", StringComparison.OrdinalIgnoreCase);
}

public class ParamInfo
{
    [JsonPropertyName("name")]
    public string Name { get; set; } = "";

    [JsonPropertyName("type")]
    public string Type { get; set; } = "";

    [JsonPropertyName("isOut")]
    public bool IsOut { get; set; }
}

public class EnumInfo
{
    [JsonPropertyName("name")]
    public string Name { get; set; } = "";

    [JsonPropertyName("values")]
    public List<EnumValue> Values { get; set; } = new();
}

public class EnumValue
{
    [JsonPropertyName("name")]
    public string Name { get; set; } = "";

    [JsonPropertyName("value")]
    public int Value { get; set; }
}

public class StructInfo
{
    [JsonPropertyName("name")]
    public string Name { get; set; } = "";

    [JsonPropertyName("properties")]
    public List<PropertyInfo> Properties { get; set; } = new();
}

/// <summary>UE 类型 → C# / C++ 类型映射表</summary>
public static class TypeMapper
{
    public static string ToCSharp(string ueType) => ueType switch
    {
        "float" => "float",
        "int32" => "int",
        "int" => "int",
        "bool" => "bool",
        "FString" => "string",
        "FVector" => "System.Numerics.Vector3",
        "FRotator" => "System.Numerics.Vector3",
        "void" => "void",
        // UObject* 或自定义类 → 句柄（IntPtr）
        _ when ueType.StartsWith("U") || ueType.StartsWith("A") => "System.IntPtr",
        _ => "System.IntPtr"
    };

    public static string ToCpp(string ueType) => ueType switch
    {
        "float" => "float",
        "int32" => "int32",
        "bool" => "bool",
        "FString" => "FString",
        "FVector" => "FVector",
        "FRotator" => "FRotator",
        "void" => "void",
        _ => ueType
    };
}
