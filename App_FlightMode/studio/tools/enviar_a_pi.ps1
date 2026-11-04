<#
.SYNOPSIS
  Envía FlightMode Studio (y los paquetes ROS 2) a la Raspberry Pi 5 por SSH.

.DESCRIPTION
  Empaqueta studio/, ros2/ (step_test_mode y la plantilla) y la guía sin las dependencias de Python de la PC
  (.pydeps/.venv tienen binarios x86_64 que no sirven en la Pi ARM64), lo copia con scp
  y lo desempaqueta en la Pi. Si la Pi ya tiene un config/profiles.yaml, lo conserva
  (puede contener servo_index_verified u otros ajustes de la Pi) salvo -ReemplazarPerfiles.

.EXAMPLE
  # PC, PowerShell de Windows, desde App_FlightMode\studio\tools
  .\enviar_a_pi.ps1 -Destino usuario@192.168.137.50

.EXAMPLE
  # Sólo crear el paquete (para copiarlo con USB)
  .\enviar_a_pi.ps1 -SoloEmpaquetar
#>
param(
    [string]$Destino,                          # usuario@IP-de-la-Pi
    [string]$RutaRemota = "~/App_FlightMode",  # carpeta destino en la Pi
    [switch]$ReemplazarPerfiles,               # sobrescribir profiles.yaml de la Pi
    [switch]$SoloEmpaquetar,                   # crear flightmode_pi.tgz y no enviar
    [string]$Llave = "$env:USERPROFILE\.ssh\flightmode_pi"   # llave SSH (si existe, evita la contraseña)
)
$ErrorActionPreference = "Stop"
# Opciones SSH: llave dedicada si existe; aceptar la huella de la Pi la primera vez
$opts = @("-o", "StrictHostKeyChecking=accept-new", "-o", "ConnectTimeout=10")
if (Test-Path $Llave) { $opts += @("-i", $Llave) }

$raiz = Resolve-Path (Join-Path $PSScriptRoot "..\..")
$paquete = "flightmode_pi.tgz"
$incluir = @("studio", "ros2", "docs/GUIA_PX4_ROS2_MODOS.md", "docs/CONEXION_RASPBERRY.md")
$excluir = @(".pydeps", ".venv", ".deps_arch", ".deps_stamp", "__pycache__", ".flightmode_bak", "*.pyc")

Push-Location $raiz
try {
    $args_tar = @("-czf", $paquete) + ($excluir | ForEach-Object { "--exclude=$_" }) +
                ($incluir | Where-Object { Test-Path $_ })
    & tar @args_tar
    if ($LASTEXITCODE -ne 0) { throw "tar falló" }
    $tam = "{0:N0} KB" -f ((Get-Item $paquete).Length / 1KB)
    Write-Host "Paquete creado: $raiz\$paquete ($tam)"

    if ($SoloEmpaquetar) {
        Write-Host "`nCópialo a la Pi (USB) y en la Pi ejecuta:"
        Write-Host "  mkdir -p $RutaRemota && tar -xzf flightmode_pi.tgz -C $RutaRemota && chmod +x $RutaRemota/studio/run.sh $RutaRemota/studio/tools/*.sh"
        return
    }
    if (-not $Destino) { throw "Falta -Destino usuario@IP-de-la-Pi (o usa -SoloEmpaquetar)" }

    Write-Host "Copiando a ${Destino}:~/ ..."
    & scp @opts $paquete "${Destino}:~/$paquete"
    if ($LASTEXITCODE -ne 0) { throw "scp falló: revisa IP, usuario y que la Pi tenga SSH activo" }

    $reemplazar = if ($ReemplazarPerfiles) { "1" } else { "0" }
    $remoto = @"
set -e
R=$RutaRemota
P=`$R/studio/config/profiles.yaml
mkdir -p `$R
if [ -f "`$P" ] && [ "$reemplazar" = "0" ]; then cp "`$P" /tmp/fm_profiles_pi.yaml; fi
tar -xzf ~/$paquete -C `$R
rm -f ~/$paquete
chmod +x `$R/studio/run.sh `$R/studio/tools/*.sh
if [ -f /tmp/fm_profiles_pi.yaml ]; then
  cp `$R/studio/config/profiles.yaml `$R/studio/config/profiles.nuevo.yaml
  mv /tmp/fm_profiles_pi.yaml "`$P"
  echo "Se conservó el profiles.yaml de la Pi (el de la PC quedó como profiles.nuevo.yaml)"
fi
command -v tmux >/dev/null || echo "FALTA tmux en la Pi:  sudo apt install -y tmux"
echo "Listo en `$R. Arranque:  cd `$R/studio && ./run.sh --host 0.0.0.0"
"@
    $remoto = $remoto -replace "`r", ""
    & ssh @opts $Destino $remoto
    if ($LASTEXITCODE -ne 0) { throw "La instalación remota falló" }
}
finally {
    if (-not $SoloEmpaquetar -and (Test-Path $paquete)) { Remove-Item $paquete }
    Pop-Location
}
