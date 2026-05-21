#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>

#define SERVER_IP "127.0.0.1" // Cambialo con l'IP del server se giochi su PC diversi
#define PORT 8080

int main() {
    int sock;
    struct sockaddr_in server_addr;

    // 1. Creazione del socket
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("Errore nella creazione del socket");
        exit(1);
    }

    // Configurazione dell'indirizzo del server
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = inet_addr(SERVER_IP);

    // 2. Connessione al server
    if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
        perror("Connessione fallita. Assicurati che il server sia avviato");
        exit(1);
    }

    printf("Connesso al server di Tris!\n");

    // 3. Moltiplicazione dei processi tramite fork()
    pid_t pid = fork();

    if (pid < 0) {
        perror("Errore nella fork");
        exit(1);
    }

    if (pid == 0) {
        // --- PROCESSO FIGLIO: Gestisce la RICEZIONE ---
        // Rimane in ascolto perpetuo dei messaggi inviati dal server
        char buffer[512];
        int bytes_received;
        
        while ((bytes_received = read(sock, buffer, sizeof(buffer) - 1)) > 0) {
            buffer[bytes_received] = '\0'; // Terminatore di stringa obbligatorio
            printf("%s", buffer);
            fflush(stdout); // Forza lo svuotamento del buffer video per mostrare subito il testo
        }
        
        printf("\n[Sistema] Connessione chiusa dal server o partita terminata.\n");
        close(sock);
        exit(0); // Chiude il processo figlio
    } 
    else {
        // --- PROCESSO PADRE: Gestisce l'INVIO ---
        // Rimane in ascolto dell'input dell'utente da tastiera
        char input[16];
        
        // fgets è bloccante, ma non ferma il figlio che intanto riceve i dati dal server!
        while (fgets(input, sizeof(input), stdin) != NULL) {
            write(sock, input, strlen(input));
        }
        
        close(sock);
    }

    return 0;
}