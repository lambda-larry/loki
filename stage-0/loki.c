#include "loki.h"
#include "qbe.h"


extern int
main(int argc, const char *argv[argc])
{
	extern size_t strlen(const char *);

	log_init(stderr);


	const char *filename = argc > 1 ? argv[1] : "test/test.loki";
	struct string content = {};

	file_load_string(filename, &content);


	// {{{ lexer

	struct lex lexer = {
		.buf = content,
		.src_loc.filename.s      = filename,
		.src_loc.filename.length = strlen(filename),
	};
	struct lex checkpoint = lexer;

#if 0
	struct token token = {};
	while (lex(&lexer, &token)) {
		printf("%.*s:%d:%d: %.*s\n",
			(int)token.src_loc.filename.length,
			token.src_loc.filename.s,
			token.src_loc.line,
			token.src_loc.column,
			(int)token.sv.length,
			token.sv.s
		);
		diag_info(token, "yes lit {}, kind %i", token.type);
	}
#endif
	lexer = checkpoint;

	// }}}

	// {{{ parser
	struct ast_node *ast_module = {};

	log_info("parsing");
	if (!parse_module(&lexer, &ast_module))
		return 2;
	// }}}

	// {{{ symbol check
	if (!analyze_symbol(ast_module, &(bool){true}))
		return 1;
	// }}}
	// {{{ loop check
	if (!analyze_loop(ast_module, nullptr, &(bool){true}))
		return 3;
	// }}}
	// {{{ type check
	if (!analyze_typecheck(ast_module, 0, 0, nullptr, &(bool){true}))
		return 5;
	// }}}

	// {{{ QBE

	log_info("emiting");
	struct qbe_module module = {};

	if (!emit_qbe(ast_module, 0, &module, nullptr, &(bool){true}))
		return 4;

	// }}}

	// {{{ emit asm
	FILE *f = stdout;
	qbe_emit_module(f, &module);
	fclose(f);

	// }}}

	log_info("success");
	log_fini();

	return 0;
}
