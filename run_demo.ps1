# run_demo.ps1
# Script automatizado para ejecutar la simulacion de fallo y demostracion de recuperacion en MPI

Write-Host "======================================================================" -ForegroundColor Yellow
Write-Host "  DEMOSTRACION DE TOLERANCIA A FALLOS: CHECKPOINT Y ROLLBACK RECOVERY  " -ForegroundColor Yellow
Write-Host "======================================================================" -ForegroundColor Yellow
Write-Host ""

# 1. Asegurar que este compilado
if (-not (Test-Path "mpi_checkpoint.exe")) {
    Write-Host "El ejecutable no existe. Compilando..." -ForegroundColor Gray
    .\build.ps1
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Falla en compilacion. Abortando demo."
        exit 1
    }
}

# 2. Limpiar ejecuciones previas (solo checkpoints y bandera, no el binario)
Write-Host "Paso 1: Inicializando estado limpio..." -ForegroundColor Cyan
if (Test-Path "crash_simulated.txt") { Remove-Item "crash_simulated.txt" -Force }
Get-ChildItem "checkpoint_rank_*.bin" -ErrorAction SilentlyContinue | Remove-Item -Force
Write-Host "Estado inicial listo. Sin checkpoints previos ni banderas de fallo." -ForegroundColor Gray
Write-Host ""

# 3. Lanzar la ejecucion inicial (que provocara el fallo)
Write-Host "Paso 2: Iniciando ejecucion inicial (se simulara un fallo en Rank 1, iteracion 12)..." -ForegroundColor Cyan
Write-Host "Comando: mpiexec -n 3 .\mpi_checkpoint.exe" -ForegroundColor Gray
Write-Host "----------------------------------------------------------------------" -ForegroundColor DarkGray

# Ejecutar y capturar el fallo
mpiexec -n 3 .\mpi_checkpoint.exe

$initialExitCode = $LASTEXITCODE
Write-Host "----------------------------------------------------------------------" -ForegroundColor DarkGray
Write-Host "Ejecucion inicial finalizada con codigo de salida: $initialExitCode" -ForegroundColor Gray
if ($initialExitCode -eq 0) {
    Write-Warning "Advertencia: El programa termino con codigo 0, se esperaba un fallo."
} else {
    Write-Host "El fallo simulado aborto el proceso correctamente (como era de esperarse)." -ForegroundColor Green
}
Write-Host ""

# 4. Verificar presencia de checkpoints
Write-Host "Paso 3: Verificando archivos de checkpoints guardados tras el fallo..." -ForegroundColor Cyan
$cps = Get-ChildItem "checkpoint_rank_*.bin" -ErrorAction SilentlyContinue
if ($cps) {
    Write-Host "Se encontraron los siguientes checkpoints de consistencia global:" -ForegroundColor Gray
    foreach ($cp in $cps) {
        Write-Host " - $($cp.Name) (Tamano: $($cp.Length) bytes)" -ForegroundColor Green
    }
} else {
    Write-Error "Error: No se encontraron checkpoints guardados. La recuperacion fallara."
    exit 1
}
if (Test-Path "crash_simulated.txt") {
    Write-Host "Archivo bandera detectado: crash_simulated.txt (Fallo registrado)." -ForegroundColor Green
}
Write-Host ""

# 5. Ejecutar la recuperacion (Rollback Recovery)
Write-Host "Paso 4: Iniciando ejecucion de recuperacion (Rollback Recovery desde iteracion 10)..." -ForegroundColor Cyan
Write-Host "Comando: mpiexec -n 3 .\mpi_checkpoint.exe" -ForegroundColor Gray
Write-Host "----------------------------------------------------------------------" -ForegroundColor DarkGray

mpiexec -n 3 .\mpi_checkpoint.exe

$recoveryExitCode = $LASTEXITCODE
Write-Host "----------------------------------------------------------------------" -ForegroundColor DarkGray

if ($recoveryExitCode -eq 0) {
    Write-Host "Paso 5: La recuperacion y continuacion se completaron exitosamente!" -ForegroundColor Green
    Write-Host "Todos los procesos reanudaron desde la iteracion 10, pasaron la iteracion 12 sin fallar (gracias a la bandera) y terminaron el bucle." -ForegroundColor Green
} else {
    Write-Error "Error: La ejecucion de recuperacion fallo con codigo $recoveryExitCode."
}
Write-Host ""
Write-Host "======================================================================" -ForegroundColor Yellow
