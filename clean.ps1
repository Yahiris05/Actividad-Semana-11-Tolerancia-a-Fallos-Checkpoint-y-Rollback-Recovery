# clean.ps1
# Script para limpiar archivos temporales, checkpoints y binarios generados

Write-Host "Limpiando archivos de ejecución..." -ForegroundColor Cyan

# Eliminar binario
if (Test-Path "mpi_checkpoint.exe") {
    Remove-Item "mpi_checkpoint.exe" -Force
    Write-Host "Eliminado: mpi_checkpoint.exe" -ForegroundColor Gray
}

# Eliminar archivos de checkpoint
$checkpoints = Get-ChildItem "checkpoint_rank_*.bin" -ErrorAction SilentlyContinue
if ($checkpoints) {
    foreach ($cp in $checkpoints) {
        Remove-Item $cp.FullName -Force
        Write-Host "Eliminado checkpoint: $($cp.Name)" -ForegroundColor Gray
    }
}

# Eliminar bandera de fallo
if (Test-Path "crash_simulated.txt") {
    Remove-Item "crash_simulated.txt" -Force
    Write-Host "Eliminado: crash_simulated.txt" -ForegroundColor Gray
}

Write-Host "Limpieza completada con éxito." -ForegroundColor Green
