#include <stdio.h>
#include <stdlib.h>
#include <stdbool.h>

#define PAGE_TABLE_SIZE 256
#define TLB_SIZE 16
#define FRAME_SIZE 256
#define NUM_FRAMES 128

// ---------------- ETAPA 1 ----------------

int* ler_enderecos(const char* filename, int* quantidade) {
    FILE* f = fopen(filename, "r");
    if (!f) {
        perror("Erro ao abrir o arquivo");
        return NULL;
    }

    int capacidade = 1024;      // Capacidade inicial
    int* enderecos = malloc(capacidade * sizeof(int));
    
    if (!enderecos) {
        perror("Erro ao alocar memória");
        fclose(f);
        return NULL;
    }

    int endereco;
    int count = 0;

    while (fscanf(f, "%d", &endereco) == 1) {
        // Garante capacidade
        if (count >= capacidade) {
            capacidade *= 2;    //Dobra tamanho
            
            enderecos = realloc(enderecos, capacidade * sizeof(int));
            if (!enderecos) {
                perror("Erro ao realocar memória");
                return NULL;
            }
        }

        // usa apenas os 16 bits menores
        enderecos[count] = endereco & 0xFFFF;
        count++;
    }

    if (ferror(f)) {
        perror("Erro na leitura do arquivo");
        free(enderecos);
        fclose(f);
        return NULL;
    }

    fclose(f);

    *quantidade = count;    //devolve total lido
    return enderecos;       //devolve o vetor
}

// ---------------- ETAPA 2 ----------------

typedef struct {
    unsigned char page_number;
    unsigned char offset;
} EnderecoTraduzido;

EnderecoTraduzido extrair_endereco(int logical_address) {
    EnderecoTraduzido e;

    // Extrair 8 bits mais altos -> numero da pag - bits 15-8
    e.page_number = (logical_address >> 8) & 0xFF;

    // Extrair os 8 bits mais baixos -> deslocamento - bits 7-0
    e.offset = logical_address & 0xFF;

    return e;
}

// ---------------- ETAPA 3 ----------------

typedef struct {
    int frame_number;
    bool valid;
} PageTableEntry;

// Inicializa page table
void inicializar_page_table(PageTableEntry* page_table) {
    for (int i = 0; i < PAGE_TABLE_SIZE; i++) {
        page_table[i].frame_number = -1;            // Nenhum frame associado
        page_table[i].valid = false;                // pagina não carregada
    }
}

// Atualiza page table
void atualizar_page_table(PageTableEntry* page_table, unsigned char page_number, int frame_number) {
    page_table[page_number].frame_number = frame_number;
    page_table[page_number].valid = true;
}

// Consulta page table
int consultar_page_table(PageTableEntry* page_table, unsigned char page_number) {
    if (page_table[page_number].valid) {
        return page_table[page_number].frame_number;
    } else return -1;                               // Indica page fault
}

// ---------------- ETAPA 4 ----------------

typedef struct {
    unsigned char page_number;
    int frame_number;
    bool valid;
} TLBEntry;

// Inicializa tlb
void inicializar_tlb(TLBEntry* tlb) {
    for (int i = 0; i < TLB_SIZE; i++) {
        tlb[i].valid = false;
    }
}

// Consulta de tlb -> retorna frame_number ou -1 (miss)
int consultar_tlb(TLBEntry* tlb, unsigned char page_number, int* tlb_hit, int* tlb_miss) {
    for (int i = 0; i < TLB_SIZE; i++) {
        if (tlb[i].valid && tlb[i].page_number == page_number) {
            (*tlb_hit)++;
            return tlb[i].frame_number;             // TLB HIT
        }
    }

    (*tlb_miss)++;
    return -1;                                      // TLB MISS
}

// Inserir na TLB
void inserir_tlb(TLBEntry* tlb, unsigned char page_number, int frame_number, int* tlb_pos) {
    tlb[*tlb_pos].page_number = page_number;
    tlb[*tlb_pos].frame_number = frame_number;
    tlb[*tlb_pos].valid = true;

    // Fila FIFO (circular)
    *tlb_pos = (*tlb_pos + 1) % TLB_SIZE;
}

// Invalida vitima na TLB
void invalidar_vitima(TLBEntry* tlb, unsigned char page_number) {
    for (int i = 0; i < TLB_SIZE; i++) {
        if (tlb[i].valid && tlb[i].page_number == page_number) {
            tlb[i].valid = false;
        }
    }
}

// ---------------- ETAPA 5 (com substituição FIFO) ----------------

int carregar_pagina(PageTableEntry* page_table, TLBEntry* tlb, unsigned char page_number, signed char physical_memory[][FRAME_SIZE], int* frames_used, int* fifo_pos) {
    FILE* backing = fopen("BACKING_STORE.bin", "rb");
    if (!backing) {
        perror("Erro ao abrir o BACKING_STORE.bin");
        return -1;
    }

    int frame_to_use;
    static unsigned char frame_queue[NUM_FRAMES]; // qual pag esta em cada posicao FIFO

    if (*frames_used < NUM_FRAMES) {
        // ainda temos frames livres
        frame_to_use = *frames_used;
        // armazenamos no queue na posicao igual ao frame usado
        frame_queue[*frames_used] = page_number;
        (*frames_used)++;
        // fifo_pos permanece 0 ate preencher tudo
    } else {
        // todos os frames estão ocupados -> escolhe vítima pela posicao fifo_pos
        int victim_index = *fifo_pos;
        unsigned char victim_page = frame_queue[victim_index];
        int victim_frame = victim_index;

        // invalidar a pagina vítima na page table
        page_table[victim_page].valid = false;
        page_table[victim_page].frame_number = -1;

        // invalidar entradas da TLB que aponte para a página vítima
        invalidar_vitima(tlb, victim_page);

        // reutilizar o frame da vitima
        frame_to_use = victim_frame;

        // colocar nova página na fila (substituicao)
        frame_queue[victim_index] = page_number;

        // avançar fifo_pos
        *fifo_pos = (*fifo_pos + 1) % NUM_FRAMES;
    }

    // ler do BACKING_STORE.bin para o frame escolhido
    if (fseek(backing, ((long)page_number) * FRAME_SIZE, SEEK_SET) != 0) {
        perror("Erro no fseek do BACKING_STORE");
        fclose(backing);
        return -1;
    }

    size_t read = fread(physical_memory[frame_to_use], sizeof(signed char), FRAME_SIZE, backing);
    if (read != FRAME_SIZE) {
        perror("Erro ao ler BACKING_STORE (tamanho inexperado)");
        fclose(backing);
        return -1;
    }

    fclose(backing);

    atualizar_page_table(page_table, page_number, frame_to_use);

    return frame_to_use;
}

// ---------------- MAIN ----------------

int main(int argc, char *argv[]) {
    if (argc != 2) {
        printf("Uso: %s addresses.txt\n", argv[0]);
        return 1;
    } 

    int quantidade;
    int *enderecos = ler_enderecos(argv[1], &quantidade);
    if (!enderecos) return 1;

    // Inicialização
    PageTableEntry page_table[PAGE_TABLE_SIZE];
    inicializar_page_table(page_table);

    TLBEntry tlb[TLB_SIZE];
    inicializar_tlb(tlb);

    // Memória física
    signed char physical_memory[NUM_FRAMES][FRAME_SIZE];

    int tlb_hit = 0, tlb_miss = 0;
    int page_faults = 0;

    int tlb_pos = 0;
    int frames_used = 0;     // quantos frames já preencheram (até NUM_FRAMES)
    int fifo_pos = 0;        // índice FIFO do próximo frame a ser evicto

    printf(quantidade)

    // Tabela de impressão
    printf("---------------------------------------------------------------\n");
    printf("| %-12s | %-12s | %-12s |\n", "Logical", "Physical", "Valor");
    printf("---------------------------------------------------------------\n");

    // Loop principal de tradução
    for (int i = 0; i < quantidade; i++) {

        EnderecoTraduzido e = extrair_endereco(enderecos[i]);

        // 1. Tentar no TLB
        int frame = consultar_tlb(tlb, e.page_number, &tlb_hit, &tlb_miss);

        // 2. Se TLB miss -> procurar na Page Table
        if (frame == -1) {
            frame = consultar_page_table(page_table, e.page_number);

            // 3. Page fault -> precisa carregar do BACKING_STORE.bin
            if (frame == -1) {
                frame = carregar_pagina(page_table, tlb, e.page_number, physical_memory, &frames_used, &fifo_pos);
                page_faults++;
            }

            // 4. Inserir no TLB
            inserir_tlb(tlb, e.page_number, frame, &tlb_pos);
        }

        // 5. Obter valor físico final
        int physical_address = frame * FRAME_SIZE + e.offset;
        signed char byte_value = physical_memory[frame][e.offset];

        printf("| %-12d | %-12d | %-12d |\n",
               enderecos[i], physical_address, byte_value);
    }

    printf("---------------------------------------------------------------\n");

    printf("\n=== Estatísticas ===\n");
    printf("Page Faults: %d (%.2f%%)\n", page_faults, 100.0 * page_faults / quantidade);
    printf("TLB Hits:    %d (%.2f%%)\n", tlb_hit, 100.0 * tlb_hit / quantidade);
    printf("TLB Miss:    %d (%.2f%%)\n", tlb_miss, 100.0 * tlb_miss / quantidade);

    free(enderecos);

    return 0;
}