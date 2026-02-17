# Projeto 6 -- Gerenciador de Memória Virtual

Implementação de um simulador de tradução de endereços lógicos para físicos utilizando TLB (Translation Lookaside Buffer), tabela de páginas e paginação por demanda.

## Objetivo

Este projeto simula o processo de gerenciamento de memória virtual, incluindo:

-   Tradução de endereços lógicos (16 bits) em endereços físicos
-   Gerenciamento de TLB
-   Tratamento de falhas de página (page faults)
-   Paginação por demanda
-   Cálculo de estatísticas de desempenho

O objetivo é compreender, de forma prática, o funcionamento interno da memória virtual.

---

## Especificações do Sistema

-   Espaço de endereçamento virtual: 2¹⁶ = 65.536 bytes\
-   Tamanho da página: 256 bytes\
-   Número de páginas: 256\
-   Tamanho do quadro (frame): 256 bytes\
-   Número de quadros (fase inicial): 256\
-   Memória física: 65.536 bytes\
-   Entradas no TLB: 16

### Estrutura do Endereço Lógico (16 bits)

| Número da Página (8 bits) \| Deslocamento (8 bits) \|

---

## Processo de Tradução

1.  Extração do número da página e deslocamento.

2.  Consulta ao TLB.

    -   Hit: obtém o número do quadro.
    -   Miss: consulta a tabela de páginas.

3.  Em caso de falha de página:

    -   Leitura da página correspondente do arquivo BACKING_STORE.bin.
    -   Armazenamento em um quadro livre da memória física.
    -   Atualização da tabela de páginas e do TLB.

4.  Cálculo do endereço físico:

    endereco_fisico = (numero_do_quadro \* 256) + deslocamento

5.  Impressão do endereço lógico, endereço físico e valor do byte armazenado.

---

## Compilação

``` bash
gcc projeto6.c -o projeto6
```

---

## Execução

``` bash
./projeto6 addresses.txt
```

O programa:

-   Lê 1000 endereços lógicos do arquivo addresses.txt
-   Converte cada endereço para físico
-   Exibe o valor do byte correspondente
-   Ao final, apresenta estatísticas

---

## Estatísticas Geradas

Ao término da execução, o programa informa:

-   Taxa de falhas de página
-   Taxa de acertos do TLB

---

## Paginação por Demanda

Quando ocorre uma falha de página:

-   O programa realiza fseek() no arquivo BACKING_STORE.bin
-   Lê 256 bytes correspondentes à página
-   Armazena em um quadro livre
-   Atualiza tabela de páginas e TLB

Na configuração inicial, não há substituição de páginas, pois a memória física possui o mesmo tamanho do espaço virtual.

---

## Substituição de Página

Em uma versão estendida do projeto:

-   A memória física passa a ter 128 quadros.
-   É necessária a implementação de uma política de substituição (FIFO
    ou LRU).
-   O programa deve gerenciar quadros livres e substituir páginas quando
    necessário.

---

## Autor

Projeto desenvolvido como atividade acadêmica na disciplina de Sistemas Operacionais.
