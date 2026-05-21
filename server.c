#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>

#define PORT 8080

// Struttura che contiene i dati di UNA singola partita
typedef struct {
    int client1;
    int client2;
    char board[9];
} GameSession;

void send_board(int client_sock, char *board) {
    char buffer[256];
    sprintf(buffer, "\n %c | %c | %c \n---|---|---\n %c | %c | %c \n---|---|---\n %c | %c | %c \n\n",
            board[0], board[1], board[2], board[3], board[4], board[5], board[6], board[7], board[8]);
    write(client_sock, buffer, strlen(buffer));
}

int check_win(char *board) {
    int wins[8][3] = {
        {0,1,2}, {3,4,5}, {6,7,8}, {0,3,6}, {1,4,7}, {2,5,8}, {0,4,8}, {2,4,6}
    };
    for(int i = 0; i < 8; i++) {
        if(board[wins[i][0]] == board[wins[i][1]] && board[wins[i][1]] == board[wins[i][2]]) {
            return 1;
        }
    }
    return 0;
}

void send_msg(int sock, const char* msg) {
    write(sock, msg, strlen(msg));
}

// FUNZIONE GESTITA DA OGNI THREAD (La partita vera e propria)
void* play_game(void* arg) {
    // Scolleghiamo il thread in modo che le risorse vengano liberate automaticamente alla fine
    pthread_detach(pthread_self()); 
    
    GameSession* game = (GameSession*)arg;
    int p1 = game->client1;
    int p2 = game->client2;
    
    // Inizializza la scacchiera locale di questa partita
    for(int i=0; i<9; i++) game->board[i] = '1' + i;

    send_msg(p1, "Benvenuto Giocatore 1! Sei la 'X'. La partita inizia!\n");
    send_msg(p2, "Benvenuto Giocatore 2! Sei la 'O'. La partita inizia!\n");

    int players[2] = {p1, p2};
    char marks[2] = {'X', 'O'};
    int turn = 0;
    char buffer[16];

    while (1) {
        int current = turn % 2;
        int other = (turn + 1) % 2;

        send_board(p1, game->board);
        send_board(p2, game->board);

        send_msg(players[current], "E' il tuo turno! Scegli una casella (1-9): ");
        send_msg(players[other], "In attesa della mossa dell'avversario...\n");

        int bytes_read = read(players[current], buffer, sizeof(buffer));
        if (bytes_read <= 0) break;

        int choice = buffer[0] - '1';

        if (choice >= 0 && choice <= 8 && game->board[choice] != 'X' && game->board[choice] != 'O') {
            game->board[choice] = marks[current];

            if (check_win(game->board)) {
                send_board(p1, game->board);
                send_board(p2, game->board);
                send_msg(players[current], "COMPLIMENTI, HAI VINTO!\n");
                send_msg(players[other], "MI DISPIACE, HAI PERSO.\n");
                break;
            }
            if (turn == 8) {
                send_board(p1, game->board);
                send_board(p2, game->board);
                send_msg(p1, "PAREGGIO!\n");
                send_msg(p2, "PAREGGIO!\n");
                break;
            }
            turn++;
        } else {
            send_msg(players[current], "Mossa non valida. Riprova.\n");
        }
    }

    printf("[Stanza] Partita finita. Chiusura connessioni di questa stanza.\n");
    close(p1);
    close(p2);
    free(game); // Libera la memoria allocata per la sessione
    return NULL;
}

int main() {
    int server_sock;
    struct sockaddr_in server_addr, client_addr;
    socklen_t addr_size = sizeof(client_addr);

    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = INADDR_ANY;

    // Evita l'errore "Address already in use" se riavvii subito il server
    int opt = 1;
    setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    if (bind(server_sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Errore bind");
        exit(1);
    }

    listen(server_sock, 10);
    printf("Server Multi-Partita attivo sulla porta %d...\n", PORT);

    // CICLO INFINITO DI ACQUISIZIONE GIOCATORI
    while (1) {
        int p1 = accept(server_sock, (struct sockaddr*)&client_addr, &addr_size);
        printf("[Matchmaker] Giocatore 1 accoppiato, in attesa del secondo...\n");
        send_msg(p1, "In attesa che un secondo giocatore si colleghi...\n");

        int p2 = accept(server_sock, (struct sockaddr*)&client_addr, &addr_size);
        printf("[Matchmaker] Giocatore 2 accoppiato. Creo una nuova stanza di gioco.\n");

        // Alloca dinamicamente la memoria per la sessione (fondamentale per non sovrascrivere i dati)
        GameSession* new_game = malloc(sizeof(GameSession));
        new_game->client1 = p1;
        new_game->client2 = p2;

        // Crea il thread dedicato a QUESTA partita
        pthread_t thread_id;
        if (pthread_create(&thread_id, NULL, play_game, (void*)new_game) != 0) {
            perror("Errore nella creazione del thread");
            close(p1);
            close(p2);
            free(new_game);
        }
    }

    close(server_sock);
    return 0;
}