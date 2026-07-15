/**
 * Actividad Semana 11: Tolerancia a Fallos – Checkpoint y Rollback Recovery
 * Asignatura: Computación Distribuida / Paralela
 * Prototipo en C utilizando MPI para demostrar Checkpoint Coordinado y Rollback Recovery.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <mpi.h>

#define VECTOR_SIZE 5
#define TOTAL_ITERATIONS 20
#define CHECKPOINT_INTERVAL 5
#define CRASH_ITERATION 12
#define CRASH_RANK 1

// Nombres de archivos
#define CRASH_FLAG_FILE "crash_simulated.txt"

// Estructura para almacenar el estado del checkpoint
typedef struct {
    int rank;
    int iter;
    int data_size;
    double data[VECTOR_SIZE];
} CheckpointData;

// Función para guardar el checkpoint local en disco
void save_checkpoint(int rank, int iter, double *data, int size) {
    char filename[64];
    sprintf(filename, "checkpoint_rank_%d.bin", rank);
    
    FILE *f = fopen(filename, "wb");
    if (f == NULL) {
        fprintf(stderr, "[RANK %d] [ERROR] No se pudo abrir %s para escritura.\n", rank, filename);
        return;
    }
    
    CheckpointData cp;
    cp.rank = rank;
    cp.iter = iter;
    cp.data_size = size;
    memcpy(cp.data, data, sizeof(double) * size);
    
    size_t written = fwrite(&cp, sizeof(CheckpointData), 1, f);
    fclose(f);
    
    if (written == 1) {
        printf("[RANK %d] Checkpoint guardado localmente en archivo '%s' (iteración %d).\n", rank, filename, iter);
    } else {
        fprintf(stderr, "[RANK %d] [ERROR] Falla al escribir checkpoint en disco.\n", rank);
    }
    fflush(stdout);
}

// Función para cargar el checkpoint local desde el disco
bool load_checkpoint(int rank, int *iter, double *data, int size) {
    char filename[64];
    sprintf(filename, "checkpoint_rank_%d.bin", rank);
    
    FILE *f = fopen(filename, "rb");
    if (f == NULL) {
        return false; // El archivo no existe o no se puede abrir
    }
    
    CheckpointData cp;
    size_t read = fread(&cp, sizeof(CheckpointData), 1, f);
    fclose(f);
    
    if (read != 1) {
        fprintf(stderr, "[RANK %d] [ERROR] Archivo de checkpoint '%s' corrupto o incompleto.\n", rank, filename);
        return false;
    }
    
    if (cp.rank != rank || cp.data_size != size) {
        fprintf(stderr, "[RANK %d] [ERROR] Inconsistencia en metadatos del checkpoint.\n", rank);
        return false;
    }
    
    *iter = cp.iter;
    memcpy(data, cp.data, sizeof(double) * size);
    return true;
}

// Función para eliminar el archivo de checkpoint de este rank
void delete_checkpoint(int rank) {
    char filename[64];
    sprintf(filename, "checkpoint_rank_%d.bin", rank);
    remove(filename);
}

// Función para comprobar si el archivo de simulación de fallo existe
bool check_crash_flag() {
    FILE *f = fopen(CRASH_FLAG_FILE, "r");
    if (f != NULL) {
        fclose(f);
        return true;
    }
    return false;
}

// Función para crear el archivo de simulación de fallo
void write_crash_flag() {
    FILE *f = fopen(CRASH_FLAG_FILE, "w");
    if (f != NULL) {
        fprintf(f, "Fallo simulado ejecutado correctamente.\n");
        fclose(f);
    }
}

int main(int argc, char **argv) {
    int rank, size;
    
    // Inicialización del entorno MPI
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);
    
    // Validar requerimiento de al menos 3 procesos
    if (size < 3) {
        if (rank == 0) {
            fprintf(stderr, "[FATAL] Esta aplicación requiere un mínimo de 3 procesos MPI. Se ejecutó con %d.\n", size);
        }
        MPI_Finalize();
        return 1;
    }
    
    // Variables de computación
    double local_vector[VECTOR_SIZE];
    int start_iteration = 0;
    bool recovered = false;
    
    // Comprobar si existe un checkpoint local
    int local_has_cp = 0;
    double temp_data[VECTOR_SIZE];
    int temp_iter = 0;
    
    if (load_checkpoint(rank, &temp_iter, temp_data, VECTOR_SIZE)) {
        local_has_cp = 1;
    }
    
    // Consenso global de recuperación usando MPI_Allreduce
    // Si TODOS los procesos tienen checkpoint, procedemos con Rollback Recovery.
    // Si alguno no tiene, iniciamos desde cero para garantizar la consistencia global.
    int global_recovery_status = 0;
    MPI_Allreduce(&local_has_cp, &global_recovery_status, 1, MPI_INT, MPI_MIN, MPI_COMM_WORLD);
    
    if (global_recovery_status == 1) {
        // Rollback Recovery exitoso: restauramos el estado
        start_iteration = temp_iter;
        memcpy(local_vector, temp_data, sizeof(double) * VECTOR_SIZE);
        recovered = true;
        
        printf("[RANK %d] [ROLLBACK] Estado restaurado exitosamente desde la iteración %d.\n", rank, start_iteration);
    } else {
        // Inicialización desde cero
        start_iteration = 0;
        for (int i = 0; i < VECTOR_SIZE; i++) {
            local_vector[i] = (double)rank * 10.0 + (double)i;
        }
        printf("[RANK %d] [START] Iniciando cómputo desde cero.\n", rank);
    }
    fflush(stdout);
    
    // Sincronizar todos antes de comenzar el bucle
    MPI_Barrier(MPI_COMM_WORLD);
    
    // Bucle Computacional
    for (int iter = start_iteration; iter < TOTAL_ITERATIONS; iter++) {
        
        // Simulación de procesamiento (bucle de cómputo simple: suma de vectores y actualización)
        for (int i = 0; i < VECTOR_SIZE; i++) {
            local_vector[i] += (double)rank + (double)iter * 0.1;
        }
        
        // Impresión de depuración para ver avance del cómputo
        if (iter % 2 == 0 || iter == CRASH_ITERATION) {
            printf("[RANK %d] Iteración %d: [%.1f, %.1f, %.1f, %.1f, %.1f]\n", 
                   rank, iter, 
                   local_vector[0], local_vector[1], local_vector[2], local_vector[3], local_vector[4]);
            fflush(stdout);
        }
        
        // Checkpoint coordinado periódico
        // Se ejecuta en intervalos definidos, siempre y cuando no sea el punto de reinicio inmediato
        if ((iter + 1) % CHECKPOINT_INTERVAL == 0 && (iter + 1) < TOTAL_ITERATIONS) {
            int next_checkpoint_iter = iter + 1;
            
            // Sincronización Coordinada de Checkpoints
            // 1. Barrera de entrada para asegurar que ningún proceso se adelante antes de tomar la foto de estado
            MPI_Barrier(MPI_COMM_WORLD);
            
            // 2. Guardar estado local
            save_checkpoint(rank, next_checkpoint_iter, local_vector, VECTOR_SIZE);
            
            // 3. Barrera de salida para garantizar que todos los procesos hayan escrito en disco de forma segura
            MPI_Barrier(MPI_COMM_WORLD);
            
            if (rank == 0) {
                printf("\n>>> [SISTEMA] --- CHECKPOINT COORDINADO GLOBAL EXITOSO EN ITERACIÓN %d ---\n\n", next_checkpoint_iter);
                fflush(stdout);
            }
            MPI_Barrier(MPI_COMM_WORLD);
        }
        
        // Simulación de Fallo
        // Ocurre únicamente si:
        // - Es el rango configurado para fallar (Rank 1).
        // - Se alcanza la iteración configurada para fallar (CRASH_ITERATION = 12).
        // - El archivo de bandera de fallo simulado NO existe (es decir, es la primera ejecución y no nos hemos recuperado ya).
        if (rank == CRASH_RANK && iter == CRASH_ITERATION && !check_crash_flag()) {
            printf("\n!!! [FALLO SIMULADO] El proceso RANK %d está experimentando una falla crítica en iteración %d !!!\n", rank, iter);
            printf("!!! [FALLO SIMULADO] Abortando proceso de manera abrupta... (exit(1)) !!!\n\n");
            fflush(stdout);
            
            // Escribir la bandera para indicar al sistema que ya falló una vez y no vuelva a ciclarse tras el reinicio
            write_crash_flag();
            
            // Forzar salida abrupta
            exit(1);
        }
    }
    
    // Fin de la ejecución
    MPI_Barrier(MPI_COMM_WORLD);
    
    // Imprimir resultados finales
    printf("[RANK %d] [FIN] Bucle completado con éxito. Estado final: [%.1f, %.1f, %.1f, %.1f, %.1f]\n", 
           rank, 
           local_vector[0], local_vector[1], local_vector[2], local_vector[3], local_vector[4]);
    fflush(stdout);
    
    MPI_Barrier(MPI_COMM_WORLD);
    
    // Limpieza de archivos al finalizar satisfactoriamente (solo Rank 0 lo coordina o cada uno borra el suyo)
    delete_checkpoint(rank);
    
    if (rank == 0) {
        // Borrar el flag de fallo al final para que la siguiente demostración corra limpia
        remove(CRASH_FLAG_FILE);
        printf("\n>>> [SISTEMA] Ejecución completada. Checkpoints y bandera de fallo eliminados. <<<\n\n");
        fflush(stdout);
    }
    
    MPI_Finalize();
    return 0;
}
