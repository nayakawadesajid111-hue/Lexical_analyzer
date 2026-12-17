/*
 * main.c
 * Entry point for the lexical analyzer.
 *
 * Usage: <prog> input.c [output.txt]
 * Reads a C source file, runs the lexer on it, and writes the
 * result to an output file (default: Output.txt).
 */

#include <stdio.h>     
#include <string.h>     
#include <stdlib.h>     
#include "lexi_main.h"  /* run_lexer(), FILENAME_SIZE */

/* Prints usage instructions for the program.
 * prog: name the program was invoked with (argv[0]) */
static void help_me(const char *prog)
{
   printf("Usage: %s input.c [output.txt]\n", prog);
   printf("  If output.txt is omitted, Output.txt is used.\n");
}

/* 
 * dst  : destination buffer
 * size : total size of dst, including space for '\0'
 * src  : source string
 * Returns 0 on success, -1 if snprintf failed or the name was
 * too long and would have been truncated. */
static int copy_name(char *dst, size_t size, const char *src)
{
   int n = snprintf(dst, size, "%s", src);

   /* snprintf returns the length it WOULD have written, so
    * n >= size means the string did not fit */
   return (n < 0 || (size_t)n >= size) ? -1 : 0;
}

int main(int argc, char *argv[])
{
   /* Local buffers for the file names; size comes from lexi_main.h */
   char input_file_name[FILENAME_SIZE];
   char output_file_name[FILENAME_SIZE];

   /* Accept only 1 or 2 arguments: input file, optional output file */
   if (argc < 2 || argc > 3)
   {
      fprintf(stderr, "ERROR: Invalid input\n");
      fprintf(stderr, "help: %s --help\n", argv[0]);
      return EXIT_FAILURE;
   }

   /* Handle the "--help" flag and exit without running the lexer */
   if (argc == 2 && strcmp(argv[1], "--help") == 0)
   {
      help_me(argv[0]);
      return EXIT_SUCCESS;
   }

   /* Copy both file names into local buffers with length checking.
    * If no output name is given, fall back to "Output.txt". */
   if (copy_name(input_file_name, sizeof input_file_name, argv[1]) != 0 ||
       copy_name(output_file_name, sizeof output_file_name,
                 (argc == 3) ? argv[2] : "Output.txt") != 0)
   {
      fprintf(stderr, "ERROR: File name too long (max %d chars)\n",
              FILENAME_SIZE - 1);
      return EXIT_FAILURE;
   }

   /* Run the lexer; a non-zero return value indicates failure */
   if (run_lexer(input_file_name, output_file_name) != 0)
      return EXIT_FAILURE;

   return EXIT_SUCCESS;
}