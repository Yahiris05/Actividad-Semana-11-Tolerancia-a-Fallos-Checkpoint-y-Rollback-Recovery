# build.ps1
# Script de compilación de la aplicación MPI Checkpoint en Windows usando GCC de MSYS2 y Microsoft MPI SDK

# Verificar variables de entorno
if (-not $env:MSMPI_INC -or -not $env:MSMPI_LIB64) {
    Write-Error "Microsoft MPI SDK no detectado en las variables de entorno MSMPI_INC o MSMPI_LIB64."
    exit 1
}

# Rutas de MS-MPI (convertir a barras diagonales para evitar problemas de escape en GCC)
$mpiInc = $env:MSMPI_INC.Replace('\', '/').TrimEnd('/')
$mpiLibDir = $env:MSMPI_LIB64.Replace('\', '/').TrimEnd('/')

Write-Host "Compilando mpi_checkpoint.c..." -ForegroundColor Cyan
Write-Host "Incluyendo cabeceras desde: $mpiInc" -ForegroundColor Gray
Write-Host "Vinculando biblioteca desde: $mpiLibDir" -ForegroundColor Gray

# Ejecutar compilación con gcc
gcc -o mpi_checkpoint.exe mpi_checkpoint.c "-I$mpiInc" "-L$mpiLibDir" -lmsmpi

if ($LASTEXITCODE -eq 0) {
    Write-Host "Compilación exitosa. Generado: mpi_checkpoint.exe" -ForegroundColor Green
} else {
    Write-Error "Error de compilación."
    exit 1
}
