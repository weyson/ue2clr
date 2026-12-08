# rename-to-ue2clr.ps1
# 全局把 ue2clr 更名为 ue2clr：先按长模式做内容替换，再重命名文件/目录。
# 注意替换顺序：UE2CLR（宏）→ Ue2clr（Pascal）→ ue2clr（lower），避免子串二次命中。

$ErrorActionPreference = "Stop"
$Root = "D:\workspace\ue2clr"

# ---- 1. 内容替换（跳过 bin/obj 构建产物）----
$textExt = @(".cs",".cpp",".h",".json",".md",".ps1",".uplugin",".csproj",".txt",".editorconfig")
$files = Get-ChildItem -Path $Root -Recurse -File |
    Where-Object {
        $p = $_.FullName
        ($textExt -contains $_.Extension.ToLower()) -and
        ($p -notmatch '\\bin\\') -and ($p -notmatch '\\obj\\') -and
        ($p -notmatch '\\Runtime\\')
    }

$changed = 0
foreach ($f in $files) {
    $raw = [System.IO.File]::ReadAllText($f.FullName)
    if ($raw -notmatch 'ue2clr') { continue }
    $new = $raw.Replace('UE2CLR','UE2CLR').Replace('Ue2clr','Ue2clr').Replace('ue2clr','ue2clr')
    if ($new -ne $raw) {
        [System.IO.File]::WriteAllText($f.FullName, $new)
        $changed++
    }
}
Write-Host "内容替换文件数: $changed"

# ---- 2. 重命名文件 ----
$renamePlan = @(
    @{ Old="ue2clr.uplugin";                    New="ue2clr.uplugin" },
    @{ Old="Source\ue2clr\ue2clr.Build.cs";    New="Source\ue2clr\ue2clr.Build.cs" },
    @{ Old="Source\ue2clr\Private\Ue2clrClrHost.cpp";   New="Source\ue2clr\Private\Ue2clrClrHost.cpp" },
    @{ Old="Source\ue2clr\Private\Ue2clrModule.cpp";     New="Source\ue2clr\Private\Ue2clrModule.cpp" },
    @{ Old="Source\ue2clr\Private\Ue2clrExampleApi.cpp"; New="Source\ue2clr\Private\Ue2clrExampleApi.cpp" },
    @{ Old="Source\ue2clr\Private\Ue2clrLog.cpp";       New="Source\ue2clr\Private\Ue2clrLog.cpp" },
    @{ Old="Source\ue2clr\Public\Ue2clrClrHost.h";       New="Source\ue2clr\Public\Ue2clrClrHost.h" },
    @{ Old="Source\ue2clr\Public\Ue2clrExampleApi.h";    New="Source\ue2clr\Public\Ue2clrExampleApi.h" },
    @{ Old="Source\ue2clr\Public\Ue2clrModule.h";       New="Source\ue2clr\Public\Ue2clrModule.h" },
    @{ Old="Source\ue2clr\Public\Ue2clrLog.h";           New="Source\ue2clr\Public\Ue2clrLog.h" },
    @{ Old="Managed\ue2clr.Core\ue2clr.Core.csproj";     New="Managed\ue2clr.Core\ue2clr.Core.csproj" },
    @{ Old="Managed\ue2clr.Core\Native\Ue2clrNative.cs"; New="Managed\ue2clr.Core\Native\Ue2clrNative.cs" }
)
foreach ($r in $renamePlan) {
    $o = Join-Path $Root $r.Old
    $n = Join-Path $Root $r.New
    if ((Test-Path $o) -and -not (Test-Path $n)) { Rename-Item -LiteralPath $o -NewName (Split-Path $n -Leaf) }
}
Write-Host "文件重命名完成"

# ---- 3. 重命名目录（先深后浅）----
$dirPlan = @(
    @{ Old="Managed\ue2clr.Core"; New="Managed\ue2clr.Core" },
    @{ Old="Source\ue2clr";      New="Source\ue2clr" }
)
foreach ($d in $dirPlan) {
    $o = Join-Path $Root $d.Old
    $n = Join-Path $Root $d.New
    if ((Test-Path $o) -and -not (Test-Path $n)) { Rename-Item -LiteralPath $o -NewName (Split-Path $n -Leaf) }
}
Write-Host "目录重命名完成"

# ---- 4. 清理 Managed 下旧 dll/pdb（后续 build 会复制新的）----
Remove-Item -Force "Managed\ue2clr.Core.dll","Managed\ue2clr.Core.pdb","Managed\ue2clr.Core.runtimeconfig.json","Managed\GameLogic.dll","Managed\GameLogic.pdb" -ErrorAction SilentlyContinue
Write-Host "旧 Managed 产物已清理"
