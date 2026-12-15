#ifndef LEX_H
#define LEX_H

#include <stdint.h>
#include <stddef.h>

enum token_type : int16_t
{
	TT_NONE,
	TT_ERR,
	TT_LIT_NUM,
	TT_IDENT,
	TT_COMMA,
	TT_AMP,
	TT_BAR,
	TT_CARET,
	TT_AMPAMP,
	TT_BARBAR,
	TT_EQUALEQUAL,
	TT_BANGEQUAL,
	TT_LTLT,
	TT_LTLTPLUS,
	TT_LTLTMINUS,
	TT_GTGTPLUS,
	TT_GTGTMINUS,
	TT_LTLTEQUAL,
	TT_LTLTPLUSEQUAL,
	TT_LTLTMINUSEQUAL,
	TT_GTGTPLUSEQUAL,
	TT_GTGTMINUSEQUAL,
	TT_LT_EQUAL_MINUS,
	TT_LT_EQUAL_PLUS,
	TT_GT_EQUAL_MINUS,
	TT_GT_EQUAL_PLUS,
	TT_GT_MINUS,
	TT_GT_PLUS,
	TT_LT_MINUS,
	TT_LT_PLUS,
	TT_PLUSPLUS,
	TT_MINUSMINUS,
	TT_EQUAL,
	TT_PLUS,
	TT_MINUS,
	TT_ASTERISK,
	TT_SLASHPLUS,
	TT_SLASHMINUS,
	TT_PERCENTPLUS,
	TT_PERCENTMINUS,
	TT_PLUSEQUAL,
	TT_MINUSEQUAL,
	TT_ASTERISKEQUAL,
	TT_SLASHPLUSEQUAL,
	TT_SLASHMINUSEQUAL,
	TT_PERCENTPLUSEQUAL,
	TT_PERCENTMINUSEQUAL,
	TT_AMPEQUAL,
	TT_BAREQUAL,
	TT_CARETEQUAL,
	TT_LPAREN,
	TT_RPAREN,
	TT_LBRACE,
	TT_RBRACE,
	TT_SEMICOLON,
	TT_KW_EXTERN,
	TT_KW_STATIC,
	TT_KW_RETURN,
	TT_KW_IF,
	TT_KW_ELSE,
	TT_KW_LOOP,
	TT_KW_BREAK,
	TT_KW_CONTINUE,
	TT_LAST,
};

#ifndef lex_sv
struct lex_sv {
	size_t length;
	const char *s;
};
#endif

struct src_loc {
	struct lex_sv filename;
	uint32_t line;
	uint32_t column;
};

struct token {
	enum token_type type;
	int16_t line_offset;
	struct lex_sv sv;

	struct src_loc src_loc;
};

struct lex {
	struct lex_sv buf;
	struct {
		int32_t pos;
		int32_t line_marker;
	} cursor;

	struct src_loc src_loc;
};

extern bool lex(struct lex *lex, struct token *ret);

#endif
