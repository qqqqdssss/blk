# BLK360 G2：控制扫描并保存点云

这个工具完成以下流程：

1. 通过网络连接 BLK360 G2；
2. 按指定点云密度启动一次不拍照的扫描；
3. 在控制台显示扫描、下载和处理进度；
4. 将点云转换为笛卡尔坐标并保存为 CSV。

CSV 每行包含 `x,y,z,intensity`，坐标单位为米。

## 准备

- Windows 10/11 64 位；
- Visual Studio 2022，并安装“使用 C++ 的桌面开发”；
- CMake 3.18 或更高版本；
- 电脑已连接扫描仪的 Wi-Fi；
- 能够访问扫描仪默认地址 `10.10.1.1`。

## 编译

在 SDK 根目录打开“Developer PowerShell for VS 2022”，执行：

```powershell
cmake -S samples -B samples/build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH="$PWD"
cmake --build samples/build --config Release --target BLK360G2Sample-ScanToLocal
```

生成的程序位于：

```text
samples/build/23-scan-to-local/Release/BLK360G2Sample-ScanToLocal.exe
```

## 使用

建议第一次先使用低密度：

```powershell
samples/build/23-scan-to-local/Release/BLK360G2Sample-ScanToLocal.exe `
  --density low `
  --output "D:\BLK360Data\scan01.csv" `
  --name "scan01"
```

所有参数：

```text
--ip       扫描仪地址，默认 10.10.1.1
--density  ultralow、low、medium 或 high，默认 low
--output   本地点云文件路径，默认 pointcloud.csv
--name     保存在扫描仪中的扫描站名称，默认 SDK scan
```

运行期间不要关闭扫描仪、切换电脑网络或关闭程序。扫描数据仍会保存在扫描仪中；这个工具不会删除设备上的扫描站。
