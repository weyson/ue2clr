using System.Text.Json;
using BindingGenerator;

// ---- M3 绑定生成器入口 ----
// 用法: BindingGenerator.exe <reflection.json> <outputDir>
// 输出: <outputDir>/GeneratedCSharp/*.cs
//       <outputDir>/GeneratedCpp/*_CSharp.h / *_CSharp.cpp

if (args.Length < 2)
{
    Console.WriteLine("用法: BindingGenerator.exe <reflection.json> <outputDir>");
    return 1;
}

string inputPath = args[0];
string outputDir = args[1];

if (!File.Exists(inputPath))
{
    Console.Error.WriteLine($"错误: 找不到输入文件 {inputPath}");
    return 1;
}

// 1. 读取反射数据
string json = await File.ReadAllTextAsync(inputPath);
var options = new JsonSerializerOptions { PropertyNameCaseInsensitive = true };
var data = JsonSerializer.Deserialize<ReflectionData>(json, options);

if (data == null)
{
    Console.Error.WriteLine("错误: 反射数据为空");
    return 1;
}

Console.WriteLine($"读取到 {data.Classes.Count} 个类, {data.Enums.Count} 个枚举, {data.Structs.Count} 个结构体");

// 2. 准备输出目录
string csharpDir = Path.Combine(outputDir, "GeneratedCSharp");
string cppDir = Path.Combine(outputDir, "GeneratedCpp");
Directory.CreateDirectory(csharpDir);
Directory.CreateDirectory(cppDir);

// 3. 为每个类生成 C# Glue + C++ 胶水类
foreach (var cls in data.Classes)
{
    // C#
    string csCode = CSharpGlueGenerator.Generate(cls);
    string csPath = Path.Combine(csharpDir, $"{cls.Name}.g.cs");
    await File.WriteAllTextAsync(csPath, csCode);
    Console.WriteLine($"  生成 C#: {csPath}");

    // C++ 头文件
    string hCode = CppGlueGenerator.GenerateHeader(cls);
    string hPath = Path.Combine(cppDir, $"{cls.Name}_CSharp.h");
    await File.WriteAllTextAsync(hPath, hCode);
    Console.WriteLine($"  生成 C++: {hPath}");

    // C++ 实现
    string cppCode = CppGlueGenerator.GenerateCpp(cls);
    string cppPath = Path.Combine(cppDir, $"{cls.Name}_CSharp.cpp");
    await File.WriteAllTextAsync(cppPath, cppCode);
    Console.WriteLine($"  生成 C++: {cppPath}");
}

Console.WriteLine("绑定生成完成。");
return 0;
