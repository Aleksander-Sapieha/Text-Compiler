// Compiler for plain text, because reasons

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>

static int run_command(const char *command, char *const argv[])
{
    pid_t pid = fork();
    if (pid < 0) {
        perror("Failed to create process");
        return -1;
    }
    if (pid == 0) {
        execvp(command, argv);
        perror(command);
        _exit(EXIT_FAILURE);
    }

    int status;
    if (waitpid(pid, &status, 0) < 0) {
        perror("Failed to wait for process");
        return -1;
    }
    return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
}

static char *executable_path(const char *assembly_file)
{
    size_t length = strlen(assembly_file);
    size_t output_length = length;

    if (length >= 4 && strcmp(assembly_file + length - 4, ".asm") == 0) {
        output_length -= 4;
    } else if (length >= 2 && strcmp(assembly_file + length - 2, ".s") == 0) {
        output_length -= 2;
    }

    char *path = malloc(output_length + 1);
    if (!path) {
        fprintf(stderr, "Out of memory\n");
        exit(EXIT_FAILURE);
    }
    memcpy(path, assembly_file, output_length);
    path[output_length] = '\0';
    return path;
}

void compile(const char *input_file, const char *output_asm)
{
    FILE *input = fopen(input_file, "rb");
    if (!input) {
        perror("Failed to open input file");
        exit(EXIT_FAILURE);
    }

    if (fseek(input, 0, SEEK_END) != 0) {
        perror("Failed to seek input file");
        fclose(input);
        exit(EXIT_FAILURE);
    }
    long input_size = ftell(input);
    if (input_size < 0) {
        perror("Failed to determine input file size");
        fclose(input);
        exit(EXIT_FAILURE);
    }
    rewind(input);

    unsigned char *contents = malloc(input_size > 0 ? (size_t)input_size : 1);
    if (!contents) {
        fprintf(stderr, "Out of memory\n");
        fclose(input);
        exit(EXIT_FAILURE);
    }

    size_t bytes_read = fread(contents, 1, (size_t)input_size, input);
    fclose(input);
    if (bytes_read != (size_t)input_size) {
        fprintf(stderr, "Failed to read input file\n");
        free(contents);
        exit(EXIT_FAILURE);
    }

    FILE *output = fopen(output_asm, "w");
    if (!output) {
        perror("Failed to open output assembly file");
        free(contents);
        exit(EXIT_FAILURE);
    }
    fprintf(output, "section .data\n");
    fprintf(output, "contents db ");
    for (size_t i = 0; i < bytes_read; ++i) {
        if (i != 0) {
            fputc(',', output);
        }
        fprintf(output, "%u", (unsigned int)contents[i]);
    }
    int append_newline = bytes_read == 0 || contents[bytes_read - 1] != '\n';
    if (append_newline) {
        if (bytes_read != 0) {
            fputc(',', output);
        }
        fprintf(output, "10");
    }
    fprintf(output, "\n");
    fprintf(output, "contents_length equ %zu\n", bytes_read + (size_t)append_newline);
    fprintf(output, "section .text\n");
    fprintf(output, "global _start\n");
    fprintf(output, "_start:\n");
    fprintf(output, "    call print_string\n");
    fprintf(output, "    jmp exit\n");

    fprintf(output, "print_string:\n");
    fprintf(output, "    mov rax, 1\n");
    fprintf(output, "    mov rdi, 1\n");
    fprintf(output, "    mov rsi, contents\n");
    fprintf(output, "    mov rdx, contents_length\n");
    fprintf(output, "    syscall\n");
    fprintf(output, "    ret\n");

    fprintf(output, "exit:\n");
    fprintf(output, "    mov rax, 60\n");
    fprintf(output, "    xor rdi, rdi\n");
    fprintf(output, "    syscall\n");
    if (fclose(output) != 0) {
        perror("Failed to write output assembly file");
        free(contents);
        exit(EXIT_FAILURE);
    }
    free(contents);
}

int main(int argc, char *argv[])
{
    if (argc != 3) {
        fprintf(stderr, "Usage: %s <input_file> <output_file>\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (strcmp(argv[1], "--help") == 0) {
        printf("Usage: %s <input_file> <output_file>\n", argv[0]);
        puts("Supports compiling a text file into an executable that prints its contents.");
        puts("Designed for: ");
        puts(".txt");
        puts(".rst");
        puts(".pytb");
        puts(".eml");
        puts(".mimic");
        puts("But works with other text files as well.");
        return EXIT_FAILURE;
    }

    compile(argv[1], argv[2]);

    char *output = executable_path(argv[2]);
    size_t object_length = strlen(output) + 3;
    char *object = malloc(object_length);
    if (!object) {
        fprintf(stderr, "Out of memory\n");
        free(output);
        return EXIT_FAILURE;
    }
    snprintf(object, object_length, "%s.o", output);

    char *nasm_args[] = {"nasm", "-f", "elf64", "-o", object, argv[2], NULL};
    if (run_command("nasm", nasm_args) != 0) {
        fprintf(stderr, "Failed to assemble %s\n", argv[2]);
        free(object);
        free(output);
        return EXIT_FAILURE;
    }

    char *ld_args[] = {"ld", "-o", output, object, NULL};
    if (run_command("ld", ld_args) != 0) {
        fprintf(stderr, "Failed to link %s\n", output);
        unlink(object);
        free(object);
        free(output);
        return EXIT_FAILURE;
    }

    unlink(object);
    if (strcmp(argv[2], output) != 0) {
        unlink(argv[2]);
    }
    free(object);
    free(output);
    return EXIT_SUCCESS;
}