#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "cabeceras.h"

#define LONGITUD_COMANDO 100

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps);
int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2);
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup);
int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre);
void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos);
int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombreantiguo, char *nombrenuevo);
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_DATOS *memdatos, char *nombre);
int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_BYTE_MAPS *ext_bytemaps,
           EXT_SIMPLE_SUPERBLOCK *ext_superblock, char *nombre, FILE *fich);
int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, EXT_BYTE_MAPS *ext_bytemaps,
           EXT_SIMPLE_SUPERBLOCK *ext_superblock, EXT_DATOS *memdatos,
           char *nombreorigen, char *nombredestino, FILE *fich);
void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, FILE *fich);
void GrabarByteMaps(EXT_BYTE_MAPS *ext_bytemaps, FILE *fich);
void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *ext_superblock, FILE *fich);
void GrabarDatos(EXT_DATOS *memdatos, FILE *fich);

static int buscar_inodo_libre_copiar(EXT_BYTE_MAPS *bytemaps) {
    for (int i = 0; i < MAX_INODOS; i++) {
        if (bytemaps->bmap_inodos[i] == 0) {
            return i;
        }
    }
    return -1;
}

static int buscar_bloque_libre_copiar(EXT_BYTE_MAPS *bytemaps,
                                       EXT_SIMPLE_SUPERBLOCK *sb) {
    int max_blq = (sb != NULL) ? (int)(sb->s_blocks_count - PRIM_BLOQUE_DATOS)
                               : MAX_BLOQUES_DATOS;
    for (int i = 0; i < max_blq; i++) {
        if (bytemaps->bmap_bloques[i] == 0) {
            return i + PRIM_BLOQUE_DATOS;
        }
    }
    return -1;
}

static int buscar_hueco_dir_copiar(EXT_ENTRADA_DIR *directorio) {
    for (int i = 0; i < MAX_INODOS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO ||
            directorio[i].dir_nfich[0] == '\0') {
            return i;
        }
    }
    return -1;
}


static void liberar_bloques_parciales_copiar(EXT_BYTE_MAPS *bytemaps,
                                             EXT_SIMPLE_SUPERBLOCK *sb,
                                             EXT_SIMPLE_INODE *inodo) {
    for (int i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        unsigned short blq = inodo->i_nbloque[i];
        if (blq != NULL_BLOQUE) {
            if (blq >= PRIM_BLOQUE_DATOS) {
                bytemaps->bmap_bloques[blq - PRIM_BLOQUE_DATOS] = 0;
            } else {
                bytemaps->bmap_bloques[blq] = 0;
            }
            if (sb != NULL) {
                sb->s_free_blocks_count++;
            }
            inodo->i_nbloque[i] = NULL_BLOQUE;
        }
    }
    inodo->size_fichero = 0;
}

int main(void) {
    char comando[LONGITUD_COMANDO];
    char orden[LONGITUD_COMANDO];
    char argumento1[LONGITUD_COMANDO];
    char argumento2[LONGITUD_COMANDO];

    EXT_SIMPLE_SUPERBLOCK ext_superblock;
    EXT_BYTE_MAPS ext_bytemaps;
    EXT_BLQ_INODOS ext_blq_inodos;
    EXT_ENTRADA_DIR directorio[MAX_FICHEROS];
    EXT_DATOS memdatos[MAX_BLOQUES_DATOS];
    EXT_DATOS datosfich[MAX_BLOQUES_PARTICION];

    int grabardatos = 0;
    FILE *fent;

    fent = fopen("particion.bin", "r+b");
    if (fent == NULL) {
        perror("ERROR: No se pudo abrir particion.bin");
        return 1;
    }

    size_t leidos = fread(datosfich, SIZE_BLOQUE, MAX_BLOQUES_PARTICION, fent);
    if (leidos != MAX_BLOQUES_PARTICION) {
        fprintf(stderr, "ERROR: Lectura incompleta de particion.bin (%zu/%d bloques)\n",
                leidos, MAX_BLOQUES_PARTICION);
        fclose(fent);
        return 1;
    }

    memcpy(&ext_superblock, &datosfich[0], SIZE_BLOQUE);
    memcpy(&ext_bytemaps, &datosfich[1], SIZE_BLOQUE);
    memcpy(&ext_blq_inodos, &datosfich[2], SIZE_BLOQUE);
    memcpy(directorio, &datosfich[3], sizeof(directorio));
    memcpy(memdatos, &datosfich[PRIM_BLOQUE_DATOS], MAX_BLOQUES_DATOS * SIZE_BLOQUE);

    for (;;) {
        do {
            printf(">> ");
            fflush(stdout);
            if (fgets(comando, LONGITUD_COMANDO, stdin) == NULL) {
                printf("\n");
                strcpy(orden, "salir");
                break;
            }
        } while (ComprobarComando(comando, orden, argumento1, argumento2) != 0);

        if (strcmp(orden, "salir") == 0) {
            GrabarDatos(memdatos, fent);
            fclose(fent);
            return 0;
        } else if (strcmp(orden, "info") == 0) {
            LeeSuperBloque(&ext_superblock);
        } else if (strcmp(orden, "bytemaps") == 0) {
            Printbytemaps(&ext_bytemaps);
        } else if (strcmp(orden, "dir") == 0) {
            Directorio(directorio, &ext_blq_inodos);
        } else if (strcmp(orden, "rename") == 0) {
            Renombrar(directorio, &ext_blq_inodos, argumento1, argumento2);
        } else if (strcmp(orden, "imprimir") == 0) {
            Imprimir(directorio, &ext_blq_inodos, memdatos, argumento1);
        } else if (strcmp(orden, "remove") == 0) {
            Borrar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock, argumento1, fent);
            grabardatos = 1;
        } else if (strcmp(orden, "copy") == 0) {
            Copiar(directorio, &ext_blq_inodos, &ext_bytemaps, &ext_superblock, memdatos,
                   argumento1, argumento2, fent);
            grabardatos = 1;
        } else {
            printf("ERROR: Comando ilegal [bytemaps, copy, dir, info, imprimir, rename, remove, salir]\n");
        }

        if (strcmp(orden, "rename") == 0 || strcmp(orden, "remove") == 0 || strcmp(orden, "copy") == 0) {
            Grabarinodosydirectorio(directorio, &ext_blq_inodos, fent);
            GrabarByteMaps(&ext_bytemaps, fent);
            GrabarSuperBloque(&ext_superblock, fent);
            if (grabardatos) {
                GrabarDatos(memdatos, fent);
                grabardatos = 0;
            }
        }
    }
}

int ComprobarComando(char *strcomando, char *orden, char *argumento1, char *argumento2) {
    orden[0] = '\0';
    argumento1[0] = '\0';
    argumento2[0] = '\0';

    int n = sscanf(strcomando, "%99s %99s %99s", orden, argumento1, argumento2);
    if (n <= 0) {
        return 1;
    }
    return 0;
}

/* Stubs temporales */
void LeeSuperBloque(EXT_SIMPLE_SUPERBLOCK *psup) {
    printf("Inodos libres: %u\n", psup->s_free_inodes_count);
    printf("Bloques libres: %u\n", psup->s_free_blocks_count);
    printf("Total inodos: %u\n", psup->s_inodes_count);
    printf("Total bloques: %u\n", psup->s_blocks_count);
    printf("Primer bloque de datos: %u\n", psup->s_first_data_block);
    printf("Tamano de bloque: %u\n", psup->s_block_size);
}

void Printbytemaps(EXT_BYTE_MAPS *ext_bytemaps) {
    printf("Bytemap inodos (primeros %d): ", MAX_INODOS);
    for (int i = 0; i < MAX_INODOS; i++) {
        printf("%u ", ext_bytemaps->bmap_inodos[i]);
    }
    printf("\n");

    printf("Bytemap bloques (primeros %d): ", MAX_BLOQUES_PARTICION);
    for (int i = 0; i < MAX_BLOQUES_PARTICION; i++) {
        printf("%u ", ext_bytemaps->bmap_bloques[i]);
    }
    printf("\n");
}

int BuscaFich(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos, char *nombre) {
    (void)inodos;
    if (nombre == NULL || nombre[0] == '\0') {
        return -1;
    }

    for (int i = 0; i < MAX_FICHEROS; i++) {
        if (directorio[i].dir_inodo != NULL_INODO &&
            directorio[i].dir_nfich[0] != '\0' &&
            strcmp(directorio[i].dir_nfich, nombre) == 0) {
            return i;
        }
    }
    return -1;
}

void Directorio(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos) {
    for (int i = 0; i < MAX_FICHEROS; i++) {
        unsigned short n_inodo = directorio[i].dir_inodo;
        if (n_inodo == NULL_INODO || directorio[i].dir_nfich[0] == '\0') {
            continue;
        }

        EXT_SIMPLE_INODE inodo = inodos->blq_inodos[n_inodo];
        printf("%-20s inodo:%2u  tam:%6u  bloques:",
               directorio[i].dir_nfich, n_inodo, inodo.size_fichero);

        for (int b = 0; b < MAX_NUMS_BLOQUE_INODO; b++) {
            if (inodo.i_nbloque[b] != NULL_BLOQUE) {
                printf(" %u", inodo.i_nbloque[b]);
            }
        }
        printf("\n");
    }
}


int Renombrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
              char *nombreantiguo, char *nombrenuevo) {
    (void)inodos;

    if (nombreantiguo == NULL || nombrenuevo == NULL ||
        nombreantiguo[0] == '\0' || nombrenuevo[0] == '\0') {
        printf("ERROR: Nombre no valido\n");
        return -1;
    }

    int idx_ant = BuscaFich(directorio, inodos, nombreantiguo);
    if (idx_ant == -1) {
        printf("ERROR: No existe el fichero %s\n", nombreantiguo);
        return -1;
    }

    if (BuscaFich(directorio, inodos, nombrenuevo) != -1) {
        printf("ERROR: Ya existe un fichero llamado %s\n", nombrenuevo);
        return -1;
    }

    strncpy(directorio[idx_ant].dir_nfich, nombrenuevo, LEN_NFICH - 1);
    directorio[idx_ant].dir_nfich[LEN_NFICH - 1] = '\0';
    return 0;
}
int Imprimir(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
             EXT_DATOS *memdatos, char *nombre) {
    int idx = BuscaFich(directorio, inodos, nombre);
    if (idx == -1) {
        printf("ERROR: No existe el fichero %s\n", nombre);
        return -1;
    }

    unsigned short n_inodo = directorio[idx].dir_inodo;
    EXT_SIMPLE_INODE inodo = inodos->blq_inodos[n_inodo];
    unsigned int restante = inodo.size_fichero;

    for (int i = 0; i < MAX_NUMS_BLOQUE_INODO && restante > 0; i++) {
        unsigned short bloque = inodo.i_nbloque[i];
        if (bloque == NULL_BLOQUE) {
            continue;
        }

        size_t a_leer = restante < SIZE_BLOQUE ? restante : SIZE_BLOQUE;
        fwrite(memdatos[bloque - PRIM_BLOQUE_DATOS].dato, 1, a_leer, stdout);
        restante -= (unsigned int)a_leer;
    }

    printf("\n");
    return 0;
}



int Borrar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *bytemaps, EXT_SIMPLE_SUPERBLOCK *superbloque,
           char *nombre, FILE *fich) {
    int idx = BuscaFich(directorio, inodos, nombre);
    if (idx == -1) {
        printf("ERROR: No existe el fichero %s\n", nombre);
        return -1;
    }

    unsigned int n_inodo = directorio[idx].dir_inodo;
    EXT_SIMPLE_INODE *inodo = &inodos->blq_inodos[n_inodo];

    for (int i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        unsigned short bloque = inodo->i_nbloque[i];
        if (bloque != NULL_BLOQUE) {
            bytemaps->bmap_bloques[bloque] = 0;
            inodo->i_nbloque[i] = NULL_BLOQUE;
            if (superbloque != NULL) {
                superbloque->s_free_blocks_count++;
            }
        }
    }

    inodo->size_fichero = 0;
    bytemaps->bmap_inodos[n_inodo] = 0;
    if (superbloque != NULL) {
        superbloque->s_free_inodes_count++;
    }

    directorio[idx].dir_inodo = NULL_INODO;
    directorio[idx].dir_nfich[0] = '\0';

    (void)fich; // Úsalo si tu Grabarinodosydirectorio o guardado lo necesita
    return 0;
}


int Copiar(EXT_ENTRADA_DIR *directorio, EXT_BLQ_INODOS *inodos,
           EXT_BYTE_MAPS *bytemaps, EXT_SIMPLE_SUPERBLOCK *superbloque,
           EXT_DATOS *memdatos, char *origen, char *destino, FILE *fich) {
    (void)fich;

    int idx_orig = BuscaFich(directorio, inodos, origen);
    if (idx_orig == -1) {
        printf("ERROR: No existe el fichero %s\n", origen);
        return -1;
    }

    if (BuscaFich(directorio, inodos, destino) != -1) {
        printf("ERROR: Ya existe el fichero %s\n", destino);
        return -1;
    }

    int idx_dir = buscar_hueco_dir_copiar(directorio);
    int n_inodo_nuevo = buscar_inodo_libre_copiar(bytemaps);
    if (idx_dir == -1 || n_inodo_nuevo == -1) {
        printf("ERROR: No hay espacio en directorio o inodos\n");
        return -1;
    }

    unsigned int n_inodo_orig = directorio[idx_orig].dir_inodo;
    EXT_SIMPLE_INODE *inodo_orig = &inodos->blq_inodos[n_inodo_orig];
    EXT_SIMPLE_INODE *inodo_nuevo = &inodos->blq_inodos[n_inodo_nuevo];

    for (int i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        inodo_nuevo->i_nbloque[i] = NULL_BLOQUE;
    }
    inodo_nuevo->size_fichero = 0;

    unsigned int restante = inodo_orig->size_fichero;
    int blq_idx = 0;

    for (int i = 0; i < MAX_NUMS_BLOQUE_INODO && restante > 0; i++) {
        unsigned short blq_orig = inodo_orig->i_nbloque[i];
        if (blq_orig == NULL_BLOQUE) {
            continue;
        }

        int blq_nuevo = buscar_bloque_libre_copiar(bytemaps, superbloque);
        if (blq_nuevo == -1) {
            printf("ERROR: No hay bloques libres suficientes\n");
            liberar_bloques_parciales_copiar(bytemaps, superbloque, inodo_nuevo);
            return -1;
        }

        size_t a_copiar = restante < sizeof(EXT_DATOS) ? restante : sizeof(EXT_DATOS);
        memset(memdatos[blq_nuevo - PRIM_BLOQUE_DATOS].dato, 0, sizeof(EXT_DATOS));
        memcpy(memdatos[blq_nuevo - PRIM_BLOQUE_DATOS].dato,
               memdatos[blq_orig - PRIM_BLOQUE_DATOS].dato,
               a_copiar);

        bytemaps->bmap_bloques[blq_nuevo - PRIM_BLOQUE_DATOS] = 1;
        if (superbloque != NULL && superbloque->s_free_blocks_count > 0) {
            superbloque->s_free_blocks_count--;
        }

        inodo_nuevo->i_nbloque[blq_idx++] = (unsigned short)blq_nuevo;
        restante -= (unsigned int)a_copiar;
    }

    inodo_nuevo->size_fichero = inodo_orig->size_fichero;
    bytemaps->bmap_inodos[n_inodo_nuevo] = 1;
    if (superbloque != NULL && superbloque->s_free_inodes_count > 0) {
        superbloque->s_free_inodes_count--;
    }

    strncpy(directorio[idx_dir].dir_nfich, destino, LEN_NFICH - 1);
    directorio[idx_dir].dir_nfich[LEN_NFICH - 1] = '\0';
    directorio[idx_dir].dir_inodo = (unsigned short)n_inodo_nuevo;

    return 0;
}
<<<<<<< HEAD
=======


static int buscar_inodo_libre_copiar(EXT_BYTE_MAPS *bytemaps) {
    for (int i = 0; i < MAX_INODOS; i++) {
        if (bytemaps->bmap_inodos[i] == 0) {
            return i;
        }
    }
    return -1;
}

static int buscar_bloque_libre_copiar(EXT_BYTE_MAPS *bytemaps,
                                       EXT_SIMPLE_SUPERBLOCK *sb) {
    int max_blq = (sb != NULL) ? (int)(sb->s_blocks_count - PRIM_BLOQUE_DATOS)
                               : MAX_BLOQUES_DATOS;
    for (int i = 0; i < max_blq; i++) {
        if (bytemaps->bmap_bloques[i] == 0) {
            return i + PRIM_BLOQUE_DATOS;
        }
    }
    return -1;
}

static int buscar_hueco_dir_copiar(EXT_ENTRADA_DIR *directorio) {
    for (int i = 0; i < MAX_INODOS; i++) {
        if (directorio[i].dir_inodo == NULL_INODO ||
            directorio[i].dir_nfich[0] == '\0') {
            return i;
        }
    }
    return -1;
}


static void liberar_bloques_parciales_copiar(EXT_BYTE_MAPS *bytemaps,
                                             EXT_SIMPLE_SUPERBLOCK *sb,
                                             EXT_SIMPLE_INODE *inodo) {
    for (int i = 0; i < MAX_NUMS_BLOQUE_INODO; i++) {
        unsigned short blq = inodo->i_nbloque[i];
        if (blq != NULL_BLOQUE) {
            if (blq >= PRIM_BLOQUE_DATOS) {
                bytemaps->bmap_bloques[blq - PRIM_BLOQUE_DATOS] = 0;
            } else {
                bytemaps->bmap_bloques[blq] = 0;
            }
            if (sb != NULL) {
                sb->s_free_blocks_count++;
            }
            inodo->i_nbloque[i] = NULL_BLOQUE;
        }
    }
    inodo->size_fichero = 0;
}

void Grabarinodosydirectorio(EXT_ENTRADA_DIR *directorio,
                             EXT_BLQ_INODOS *inodos, FILE *fich) {
    if (fich == NULL || directorio == NULL || inodos == NULL) {
        return;
    }

    /* Bloque de inodos (en simul_ext suele ir en el bloque 2) */
    fseek(fich, (long)(2 * SIZE_BLOQUE), SEEK_SET);
    fwrite(inodos, sizeof(EXT_BLQ_INODOS), 1, fich);

    /* Bloque de directorio (justo después de los inodos, bloque 3) */
    fseek(fich, (long)(3 * SIZE_BLOQUE), SEEK_SET);
    fwrite(directorio, sizeof(EXT_ENTRADA_DIR), MAX_INODOS, fich);

    fflush(fich);
}


void GrabarByteMaps(EXT_BYTE_MAPS *bytemaps, FILE *fich) {
    fseek(fich, 1 * SIZE_BLOQUE, SEEK_SET);
    fwrite(bytemaps, sizeof(EXT_BYTE_MAPS), 1, fich);
}

void GrabarSuperBloque(EXT_SIMPLE_SUPERBLOCK *sb, FILE *fich) {
    fseek(fich, 0 * SIZE_BLOQUE, SEEK_SET);
    fwrite(sb, sizeof(EXT_SIMPLE_SUPERBLOCK), 1, fich);
}

void GrabarTodo(EXT_SIMPLE_SUPERBLOCK *sb, EXT_BYTE_MAPS *bytemaps,
                EXT_BLQ_INODOS *inodos, EXT_ENTRADA_DIR *directorio,
                FILE *fich) {
    if (fich == NULL) {
        return;
    }
    GrabarSuperBloque(sb, fich);
    GrabarByteMaps(bytemaps, fich);
    Grabarinodosydirectorio(directorio, inodos, fich);
    fflush(fich);
}

void GrabarDatos(EXT_DATOS *memdatos, FILE *fich) {
    if (fich == NULL || memdatos == NULL) {
        return;
    }
    fseek(fich, PRIM_BLOQUE_DATOS * SIZE_BLOQUE, SEEK_SET);
    fwrite(memdatos, SIZE_BLOQUE, MAX_BLOQUES_DATOS, fich);
    fflush(fich);
}

