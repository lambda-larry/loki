#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "lex.h"

#define RET_CAP(tok, t1, t2) (                                                                     \
	(lex->src_loc.column = t1 - lex->cursor.line_marker + 1),                                  \
	(*ret = (struct token){                                                                    \
		.type        = tok,                                                                \
		.line_offset = lex->cursor.line_marker - (t1),                                     \
		.src_loc     = lex->src_loc,                                                       \
		.sv          = {.s = &lex->buf.s[(t1)], .length = (t2) - (t1)}                     \
	}), true)

#define RET(tok) RET_CAP(tok, begin, lex->cursor.pos)

#define NEW_LINE() do {                                                                            \
		lex->src_loc.line++;                                                               \
		lex->cursor.line_marker = lex->cursor.pos;                                         \
	} while (false)

extern bool
lex(struct lex *lex, struct token *ret)
{
	if (0 == lex->buf.length) {
		return false;
	}

	/*!re2c
	  re2c:yyfill:enable = 0;
	  re2c:case-ranges   = 1;
	  re2c:eof           = 0;
	  re2c:api           = generic;
	  re2c:api:style     = free-form;
	  re2c:encoding:utf8 = 1;
	  re2c:tags          = 1;
	  re2c:define:YYCTYPE     = "uint8_t";
	  re2c:define:YYPEEK      = "lex->buf.s[lex->cursor.pos]";
	  re2c:define:YYSKIP      = "++lex->cursor.pos;";
	  re2c:define:YYBACKUP    = "marker = lex->cursor.pos;";
	  re2c:define:YYRESTORE   = "lex->cursor.pos = marker;";
	  re2c:define:YYLESSTHAN  = "lex->buf.length - lex->cursor.pos < @@{len}";
	  re2c:define:YYSTAGP     = "@@{tag} = lex->cursor.pos;";
	  re2c:define:YYSHIFTSTAG = "@@{tag} += @@{shift};";
	 */

	int32_t marker = 0;

lex_begin_line:
/*!stags:re2c format = '\ttypeof (lex->cursor.pos) @@ = {}; (void)@@;\n'; */

	// NOTE: Meta directive to change line number and filename kinda like
	// #line preprocessor directive in C. Not sure if I like to have this or not yet...
	if (lex->cursor.line_marker == lex->cursor.pos) {
		typeof (lex->cursor.pos) t1 = {}, t2 = {}, t3 = {}, t4 = {};
/*!re2c

		  "//! @lc_line " @t1 [0-9]+ @t2 " "+ @t3 [^ \x0A]+ @t4 " "* [\x0A] {
		  	uint32_t line = 0;
		  	for (int32_t pos = t1; pos < t2; pos++) {
				line *= 10;
				line += lex->buf.s[pos] - '0' + 00;
			}
			lex->src_loc.line = line;

		  	lex->src_loc.filename.s      = &lex->buf.s[t3];
		  	lex->src_loc.filename.length = t4 - t3;
			NEW_LINE();
			goto lex_begin_line;
		  }
		  @t1 * { lex->cursor.pos = t1; goto lex_start; }
		 */
	}

lex_start:
	int32_t begin = lex->cursor.pos;

	/*!re2c

	  [\x0A] { NEW_LINE(); goto lex_begin_line; }

	  [\x20\x09\x0B\x0C\x0D]+ { goto lex_start; }

	  "///".*[\x0A] { NEW_LINE(); goto lex_begin_line; }
	  "//".*[\x0A]  { NEW_LINE(); goto lex_begin_line; }
	  "/*"          {             goto lex_comment;    }

	  "extern"   { return RET(TT_KW_EXTERN);   }
	  "static"   { return RET(TT_KW_STATIC);   }
	  "return"   { return RET(TT_KW_RETURN);   }
	  "if"       { return RET(TT_KW_IF);       }
	  "else"     { return RET(TT_KW_ELSE);     }
	  "loop"     { return RET(TT_KW_LOOP);     }
	  "break"    { return RET(TT_KW_BREAK);    }
	  "continue" { return RET(TT_KW_CONTINUE); }


	  hex = [0-9a-fA-F];
	  dec = [0-9];
	  oct = [0-7];
	  bin = [0-1];

	      dec+("'"dec+)* { return RET(TT_LIT_NUM); }
	  "0x"hex+("'"hex+)* { return RET(TT_LIT_NUM); }
	  "0b"bin+("'"bin+)* { return RET(TT_LIT_NUM); }
	  "0o"oct+("'"oct+)* { return RET(TT_LIT_NUM); }

	  [_a-zA-Z][0-9a-zA-Z_]* { return RET(TT_IDENT); }

	  "<<="  { return RET(TT_LTLTEQUAL);      }
	  "<<+=" { return RET(TT_LTLTPLUSEQUAL);  }
	  "<<-=" { return RET(TT_LTLTMINUSEQUAL); }
	  ">>+=" { return RET(TT_GTGTPLUSEQUAL);  }
	  ">>-=" { return RET(TT_GTGTMINUSEQUAL); }

	  "<<"  { return RET(TT_LTLT);      }
	  "<<+" { return RET(TT_LTLTPLUS);  }
	  "<<-" { return RET(TT_LTLTMINUS); }
	  ">>+" { return RET(TT_GTGTPLUS);  }
	  ">>-" { return RET(TT_GTGTMINUS); }

	  "&&"  { return RET(TT_AMPAMP);     }
	  "||"  { return RET(TT_BARBAR);     }

	  "=="  { return RET(TT_EQUALEQUAL);     }
	  "!="  { return RET(TT_BANGEQUAL);      }
	  "<=-" { return RET(TT_LT_EQUAL_MINUS); }
	  "<=+" { return RET(TT_LT_EQUAL_PLUS);  }
	  ">=-" { return RET(TT_GT_EQUAL_MINUS); }
	  ">=+" { return RET(TT_GT_EQUAL_PLUS);  }
	  ">-"  { return RET(TT_GT_MINUS);       }
	  ">+"  { return RET(TT_GT_PLUS);        }
	  "<-"  { return RET(TT_LT_MINUS);       }
	  "<+"  { return RET(TT_LT_PLUS);        }

	  "+="  { return RET(TT_PLUSEQUAL);         }
	  "-="  { return RET(TT_MINUSEQUAL);        }
	  "*="  { return RET(TT_ASTERISKEQUAL);     }
	  "/+=" { return RET(TT_SLASHPLUSEQUAL);    }
	  "/-=" { return RET(TT_SLASHMINUSEQUAL);   }
	  "%+=" { return RET(TT_PERCENTPLUSEQUAL);  }
	  "%-=" { return RET(TT_PERCENTMINUSEQUAL); }
	  "&="  { return RET(TT_AMPEQUAL);          }
	  "|="  { return RET(TT_BAREQUAL);          }
	  "^="  { return RET(TT_CARETEQUAL);        }

	  "++"  { return RET(TT_PLUSPLUS);   }
	  "--"  { return RET(TT_MINUSMINUS); }

	  ","   { return RET(TT_COMMA);        }
	  "&"   { return RET(TT_AMP);          }
	  "|"   { return RET(TT_BAR);          }
	  "^"   { return RET(TT_CARET);        }
	  "="   { return RET(TT_EQUAL);        }
	  "+"   { return RET(TT_PLUS);         }
	  "-"   { return RET(TT_MINUS);        }
	  "*"   { return RET(TT_ASTERISK);     }
	  "/+"  { return RET(TT_SLASHPLUS);    }
	  "/-"  { return RET(TT_SLASHMINUS);   }
	  "%+"  { return RET(TT_PERCENTPLUS);  }
	  "%-"  { return RET(TT_PERCENTMINUS); }
	  "("   { return RET(TT_LPAREN);       }
	  ")"   { return RET(TT_RPAREN);       }
	  "{"   { return RET(TT_LBRACE);       }
	  "}"   { return RET(TT_RBRACE);       }
	  ";"   { return RET(TT_SEMICOLON);    }

	  $ { return false; }

	  * { return RET(TT_ERR) && false; }

	 */

lex_comment:
	int32_t comment_nesting = 1;
lex_comment_body:
	/*!re2c
	  // / (0x2F)
	  // * (0x2A)

	  [\x0A]       { NEW_LINE(); }
	  [\x2F][\x2A] { comment_nesting++;                      goto lex_comment_body;                      }
	  [\x2A][\x2F] { comment_nesting--; if (comment_nesting) goto lex_comment_body; else goto lex_start; }
	  *    { goto lex_comment_body; }
	  $    { return false; }


	 */

	return false;
}

// vim: set ft=c.re:
