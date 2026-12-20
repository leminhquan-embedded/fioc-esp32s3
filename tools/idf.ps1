# Chạy idf.py với ESP-IDF v5.5.3 từ PowerShell bất kỳ (không cần shortcut
# "ESP-IDF 5.5 PowerShell"). Chạy từ thư mục gốc project.
#   .\tools\idf.ps1 build
#   .\tools\idf.ps1 -p COM5 flash monitor
#
# Đặt Python env 3.11 lên đầu PATH vì export.ps1 tự chọn theo bản python
# của hệ thống (đang là 3.14, không có env tương ứng).

$ErrorActionPreference = 'Stop'

Remove-Item Env:MSYSTEM -ErrorAction SilentlyContinue
$env:IDF_TOOLS_PATH      = 'C:\Espressif'
$env:IDF_PYTHON_ENV_PATH = 'C:\Espressif\python_env\idf5.5_py3.11_env'
$env:PATH                = "$env:IDF_PYTHON_ENV_PATH\Scripts;$env:PATH"

. 'C:\Espressif\frameworks\esp-idf-v5.5.3\export.ps1' | Out-Null

idf.py @args
exit $LASTEXITCODE
