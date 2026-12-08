# UE 反射数据 JSON Schema（绑定生成器输入格式）

> 目的：解耦「UE 反射读取」与「绑定代码生成」。
> 由 UE 插件侧在编辑器启动时导出此 JSON，生成器离线读取并产出 C# Glue + C++ 胶水类。

## 顶层结构

```json
{
  "version": "1.0",
  "classes": [ ... ],
  "enums": [ ... ],
  "structs": [ ... ]
}
```

## UClass 描述

```json
{
  "name": "AMyActor",
  "namespace": "MyGame",
  "baseClass": "AActor",
  "isBlueprintType": false,
  "properties": [ ... ],
  "functions": [ ... ]
}
```

## UProperty 描述

```json
{
  "name": "Health",
  "type": "float",
  "isEditable": true,
  "isReadWrite": true,
  "replication": false
}
```

支持的基础类型映射：
| UE 类型 | C# 类型 | C++ 类型 |
|---------|---------|----------|
| float | float | float |
| int32 | int | int32 |
| bool | bool | bool |
| FVector | (结构体) | FVector |
| FString | string | FString |
| UObject* | IntPtr (句柄) | UObject* |

## UFunction 描述

```json
{
  "name": "TakeDamage",
  "returnType": "float",
  "params": [
    { "name": "amount", "type": "float", "isOut": false }
  ],
  "isBlueprintCallable": true,
  "isVirtual": false
}
```

## UEnum 描述

```json
{
  "name": "EWeaponType",
  "values": [
    { "name": "Pistol", "value": 0 },
    { "name": "Rifle", "value": 1 }
  ]
}
```

## UStruct 描述

```json
{
  "name": "FDamageEvent",
  "properties": [ ... ]
}
```
