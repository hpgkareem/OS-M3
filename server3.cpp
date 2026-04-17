#include <iostream>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <openssl/evp.h>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

#define PORT 8080
#define BUFFER_SIZE 4096
#define AES_KEY "01234567890123456789012345678901"
#define AES_IV  "0123456789012345"

int aes_encrypt(char *message, int msg_len, char *encrypted_data) {
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int len1 = 0, len2 = 0;
    EVP_EncryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, (unsigned char*)AES_KEY, (unsigned char*)AES_IV);
    EVP_EncryptUpdate(ctx, (unsigned char*)encrypted_data, &len1, (unsigned char*)message, msg_len);
    EVP_EncryptFinal_ex(ctx, (unsigned char*)encrypted_data + len1, &len2);
    EVP_CIPHER_CTX_free(ctx);
    return len1 + len2;
}

int aes_decrypt(char *encrypted_data, int enc_len, char *decrypted_message) {
    EVP_CIPHER_CTX *ctx = EVP_CIPHER_CTX_new();
    int len1 = 0, len2 = 0;
    EVP_DecryptInit_ex(ctx, EVP_aes_256_cbc(), NULL, (unsigned char*)AES_KEY, (unsigned char*)AES_IV);
    EVP_DecryptUpdate(ctx, (unsigned char*)decrypted_message, &len1, (unsigned char*)encrypted_data, enc_len);
    EVP_DecryptFinal_ex(ctx, (unsigned char*)decrypted_message + len1, &len2);
    EVP_CIPHER_CTX_free(ctx);
    return len1 + len2;
}

string authenticate(char* credentials) {
    ifstream file("users.txt");
    string file_user, file_pass, file_role;
    string input(credentials);
    size_t space_pos = input.find(' ');
    if (space_pos == string::npos) return "FAILED";
    string in_user = input.substr(0, space_pos);
    string in_pass = input.substr(space_pos + 1);
    while (file >> file_user >> file_pass >> file_role) {
        if (file_user == in_user && file_pass == in_pass) return file_role;
    }
    return "FAILED";
}

string execute_command(string command) {
    char buffer[128];
    string result = "";
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe) return "Execution Failed";
    while (fgets(buffer, sizeof(buffer), pipe) != NULL) result += buffer;
    pclose(pipe);
    return (result == "") ? "Success" : result;
}

string process_command(string input, string role) {
    size_t first_space = input.find(' ');
    string cmd = input.substr(0, first_space);
    string args = (first_space != string::npos) ? input.substr(first_space + 1) : "";

    if (cmd == "LIST") return execute_command("ls -l");
    if (cmd == "READ") return execute_command("cat " + args);

    if (cmd == "COPY" || cmd == "WRITE") {
        if (role == "Entry") return "Access Denied: Entry level cannot modify files.";
        if (cmd == "COPY") return execute_command("cp " + args);
        string filename = args.substr(0, args.find(' '));
        string content = args.substr(args.find(' ') + 1);
        return execute_command("echo '" + content + "' > " + filename);
    }

    if (cmd == "DELETE" || cmd == "UPLOAD" || cmd == "DOWNLOAD") {
        if (role != "Top") return "Access Denied: Only Top level allowed.";
        if (cmd == "DELETE") return execute_command("rm " + args);
        if (cmd == "UPLOAD") {
            string fname = args.substr(0, args.find(' '));
            string data = args.substr(args.find(' ') + 1);
            ofstream of(fname);
            of << data;
            return "File Uploaded.";
        }
        ifstream inf(args);
        if (!inf) return "File Not Found.";
        return string((istreambuf_iterator<char>(inf)), istreambuf_iterator<char>());
    }

    return (cmd == "EXIT") ? "EXIT" : "Unknown Command.";
}

void* handle_client(void* socket_desc) {
    int sock = *(int*)socket_desc;
    delete (int*)socket_desc;
    char buffer[BUFFER_SIZE], text[BUFFER_SIZE];
    int valread = read(sock, buffer, BUFFER_SIZE);
    if (valread <= 0) { close(sock); pthread_exit(NULL); }
    buffer[valread] = '\0';
    string role = authenticate(buffer);
    if(role == "FAILED"){
        send(sock, "DENIED", 6, 0);
        close(sock); pthread_exit(NULL);
    }
    send(sock, "GRANTED", 7, 0);
    while (true) {
        valread = read(sock, buffer, BUFFER_SIZE);
        if (valread <= 0) break;
        int text_len = aes_decrypt(buffer, valread, text);
        text[text_len] = '\0';
        string reply = process_command(string(text), role);
        if (reply == "EXIT") break;
        int enc_len = aes_encrypt((char*)reply.c_str(), reply.length(), buffer);
        send(sock, buffer, enc_len, 0);
    }
    close(sock); pthread_exit(NULL);
}

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int addrlen = sizeof(address);
    server_fd = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);
    bind(server_fd, (struct sockaddr*)&address, sizeof(address));
    listen(server_fd, 5);
    cout << "Server running..." << endl;
    while(true) {
        new_socket = accept(server_fd, (struct sockaddr*)&address, (socklen_t*)&addrlen);
        int *new_sock = new int(new_socket);
        pthread_t tid;
        pthread_create(&tid, NULL, handle_client, (void*)new_sock);
        pthread_detach(tid);
    }
    return 0;
}
