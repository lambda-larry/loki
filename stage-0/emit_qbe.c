#include "loki.h"
#include "qbe.h"

#define last_block(body) (&(body)->data[(body)->count - 1])

extern bool
emit_qbe(struct ast_node *node, i32 mode, void *param_1, void *param_2, bool *ok)
{
	if (nullptr == node)
		return *ok;

	if (false == *ok)
		return *ok;

	set_recurse(emit_qbe);

	enum : i32
	{
		M_NORMAL,
		M_EXPR_LVALUE,
		M_EXPR_RVALUE,
	} m = mode;

	static i32 g_dst_id;

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_MODULE:
	{
		struct qbe_module *module = param_1;

		recurse(node->decl, m, module, param_2, ok);
		recurse(node->next, m, module, param_2, ok);
		return *ok;
	}
	case AST_NODE_DECL_GVAR:
	{
		struct qbe_module *module = param_1;

		struct qbe_data data = {
			.linkage.export = node->external,
			.ident.prefix   = node->symtab->symbol,
			.ident.global   = node->symtab->global,
		};
		log_todo("handle initializer");
		if (node->expr) {
			lk_assert(false, "unhandled case");
		} else {
			if (node->external) {
				recurse(node->next, m, module, param_2, ok);
				return *ok;
			}
			qbe_da_append(&data, ((struct qbe_data_item){
				.kind     = QBE_DATA_KIND_SIZE,
				.raw_size = 4,
			}));
		}
		qbe_da_append(&module->data, data);

		recurse(node->next, m, module, param_2, ok);
		return *ok;
	}
	case AST_NODE_DECL_FUNC:
	{
		struct qbe_module *module = param_1;

		if (node->stmt) {
			struct qbe_function func  = {
				.linkage.export   = node->external,
				.ident.prefix     = node->symtab->symbol,
				.ident.global     = node->symtab->global,
				.return_type.type = QBE_ABI_WORD,
			};

			for (struct ast_node *head = node->decl; head; head = head->next) {
				const struct qbe_param param = {
					.arg.type = QBE_ABI_WORD,
					.ident    = head->identifier.sv,
				};
				qbe_da_append(&func.params, param);
			}

			struct qbe_block blk_start = {
				.label.name = sv_c("start"),
			};
			for (struct ast_node *head = node->decl; head; head = head->next) {
				const struct symtab *symtab = head->symtab;
				const struct qbe_value dst = qbe_value_ident_sv(
						QBE_BT_LONG,
						symtab->symbol,
						.ident.id = symtab->id
						);
				const struct qbe_inst insts[] = {
					{
						.kind      = QBE_INST_KIND_ALLOC,
						.dst       = dst,
						.size      = qbe_value_decimal(QBE_BT_LONG, 4),
						.alignment = 4,
					},
					{
						.kind      = QBE_INST_KIND_STORE,
						.dst       = dst,
						.src       = qbe_value_ident_sv(QBE_BT_WORD, head->identifier.sv),
					},
				};
				for (size_t i = 0; i < LEN(insts); i++)
					qbe_da_append(&blk_start.inst, insts[i]);
			}
			qbe_da_append(&func.body, blk_start);

			struct qbe_block blk_body = {
				.label.name = sv_c("body"),
				.jmp.kind   = QBE_JMP_KIND_RET,
			};
			qbe_da_append(&func.body, blk_body);

			recurse(node->stmt, m, &func.body, param_2, ok);
			qbe_da_append(&module->funcs, func);
		}

		recurse(node->next, m, module, param_2, ok);
		return *ok;
	}
	case AST_NODE_DECL_FUNC_PARAM:
		return *ok;
	case AST_NODE_STMT_LIST:
	{
		struct ast_node *stmt = node;
		qbe_da(struct qbe_block) *body = param_1;
		recurse(stmt->stmt, 0, body, param_2, ok);
		return recurse(stmt->next, 0, body, param_2, ok);
	}
	case AST_NODE_STMT_RET:
	{
		log_todo("append more blocks");

		struct ast_node *stmt = node;
		qbe_da(struct qbe_block) *body = param_1;

		last_block(body)->jmp.kind = QBE_JMP_KIND_RET;

		recurse(stmt->expr, M_EXPR_RVALUE, body, &last_block(body)->jmp.value, ok);

		return recurse(stmt->next, 0, body, param_2, ok);
	}
	case AST_NODE_STMT_BREAK:
	{
		struct ast_node *stmt = node;
		qbe_da(struct qbe_block) *body = param_1;

		struct qbe_jmp old_jmp = last_block(body)->jmp;
		static i32 g_brk_cnt;

		last_block(body)->jmp.kind    = QBE_JMP_KIND_JMP;
		last_block(body)->jmp.success = (struct qbe_label){
			.id   = stmt->loop->id,
			.name = sv_c("loop_done"),
		};

		struct qbe_block blk_brk = {
			.label = { .id = ++g_brk_cnt, .name = sv_c("brk") },
			.jmp   = old_jmp,
		};
		qbe_da_append(body, blk_brk);

		return recurse(stmt->next, 0, body, param_2, ok);
	}
	case AST_NODE_STMT_CONTINUE:
	{
		struct ast_node *stmt = node;
		qbe_da(struct qbe_block) *body = param_1;

		struct qbe_jmp old_jmp = last_block(body)->jmp;
		static i32 g_cont_cnt;

		last_block(body)->jmp.kind    = QBE_JMP_KIND_JMP;
		last_block(body)->jmp.success = (struct qbe_label){
			.id   = stmt->loop->id,
			.name = stmt->loop->expr_updt
			      ? sv_c("loop_updt")
			      : sv_c("loop_cond_cont"),
		};

		struct qbe_block blk_cont = {
			.label = { .id = ++g_cont_cnt, .name = sv_c("cont") },
			.jmp   = old_jmp,
		};
		qbe_da_append(body, blk_cont);

		return recurse(stmt->next, 0, body, param_2, ok);
	}
	case AST_NODE_STMT_DECL_VAR:
	{
		struct ast_node *stmt = node;
		qbe_da(struct qbe_block) *body = param_1;

		const struct symtab *symtab = stmt->symtab;
		struct qbe_value dst = qbe_value_ident_sv(QBE_BT_LONG, symtab->symbol, .ident.id = symtab->id);

		struct qbe_inst inst = {
			.kind      = QBE_INST_KIND_ALLOC,
			.dst       = dst,
			.size      = qbe_value_decimal(QBE_BT_LONG, 4),
			.alignment = 4,
		};

		qbe_da_append(&last_block(body)->inst, inst);

		if (stmt->expr) {
			struct qbe_value src = {};
			if (recurse(stmt->expr, M_EXPR_RVALUE, body, &src, ok)) {
				struct qbe_inst inst = {
					.kind = QBE_INST_KIND_STORE,
					.dst  = dst,
					.src  = src,
				};
				qbe_da_append(&last_block(body)->inst, inst);
			}
		}

		return recurse(stmt->next, 0, body, param_2, ok);
	}
	case AST_NODE_STMT_EXPR:
	{
		struct ast_node *stmt = node;
		qbe_da(struct qbe_block) *body = param_1;

		recurse(stmt->expr, M_EXPR_RVALUE, body, &(struct qbe_value){}, ok);

		return recurse(stmt->next, 0, body, param_2, ok);
	}
	case AST_NODE_STMT_IF:
	{
		struct ast_node *stmt = node;
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_jmp old_jmp = last_block(body)->jmp;

		static i32 g_if_cnt;
		g_if_cnt++;
		struct qbe_label lbl_cond = { .id = g_if_cnt, .name = sv_c("if_cond") };
		struct qbe_label lbl_true = { .id = g_if_cnt, .name = sv_c("if_true") };
		struct qbe_label lbl_else = { .id = g_if_cnt, .name = sv_c("if_else") };
		struct qbe_label lbl_done = { .id = g_if_cnt, .name = sv_c("if_done") };

		lbl_else = stmt->f_stmt ? lbl_else : lbl_done;


		last_block(body)->jmp.kind    = QBE_JMP_KIND_JMP;
		last_block(body)->jmp.success = lbl_cond;

		struct qbe_block if_cond = {
			.label       = lbl_cond,
			.jmp.kind    = QBE_JMP_KIND_JNZ,
			.jmp.success = lbl_true,
			.jmp.failure = lbl_else,
		};
		struct qbe_block if_true = {
			.label       = lbl_true,
			.jmp.kind    = QBE_JMP_KIND_JMP,
			.jmp.success = lbl_done,
		};
		struct qbe_block if_else = {
			.label       = lbl_else,
			.jmp.kind    = QBE_JMP_KIND_JMP,
			.jmp.success = lbl_done,
		};
		struct qbe_block if_done = {
			.label = lbl_done,
			.jmp   = old_jmp,
		};
		qbe_da_append(body, if_cond);
		recurse(stmt->expr_cond, M_EXPR_RVALUE, body, &last_block(body)->jmp.value, ok);

		qbe_da_append(body, if_true);
		recurse(stmt->t_stmt, m, body, param_2, ok);
		if (stmt->f_stmt) {
			qbe_da_append(body, if_else);
			recurse(stmt->f_stmt, m, body, param_2, ok);
		}
		qbe_da_append(body, if_done);

		return recurse(stmt->next, 0, body, param_2, ok);
	}
	case AST_NODE_STMT_LOOP:
	{
		struct ast_node *stmt = node;
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_jmp old_jmp = last_block(body)->jmp;

		struct qbe_label lbl_cond_init = { .id = stmt->id, .name = sv_c("loop_cond_init") };
		struct qbe_label lbl_cond_cont = { .id = stmt->id, .name = sv_c("loop_cond_cont") };
		struct qbe_label lbl_updt      = { .id = stmt->id, .name = sv_c("loop_updt")      };
		struct qbe_label lbl_true      = { .id = stmt->id, .name = sv_c("loop_true")      };
		struct qbe_label lbl_else      = { .id = stmt->id, .name = sv_c("loop_else")      };
		struct qbe_label lbl_done      = { .id = stmt->id, .name = sv_c("loop_done")      };

		lbl_else = stmt->f_stmt    ? lbl_else : lbl_done;
		lbl_updt = stmt->expr_updt ? lbl_updt : lbl_cond_cont;


		last_block(body)->jmp.kind    = QBE_JMP_KIND_JMP;
		last_block(body)->jmp.success = lbl_cond_init;

		struct qbe_block loop_cond_init = {
			.label       = lbl_cond_init,
			.jmp.kind    = QBE_JMP_KIND_JNZ,
			.jmp.success = lbl_true,
			.jmp.failure = lbl_else,
		};
		struct qbe_block loop_true = {
			.label       = lbl_true,
			.jmp.kind    = QBE_JMP_KIND_JMP,
			.jmp.success = lbl_updt,
		};
		struct qbe_block loop_updt = {
			.label       = lbl_updt,
			.jmp.kind    = QBE_JMP_KIND_JMP,
			.jmp.success = lbl_cond_cont,
		};
		struct qbe_block loop_cond_cont = {
			.label       = lbl_cond_cont,
			.jmp.kind    = QBE_JMP_KIND_JNZ,
			.jmp.success = lbl_true,
			.jmp.failure = lbl_done,
		};
		struct qbe_block loop_else = {
			.label       = lbl_else,
			.jmp.kind    = QBE_JMP_KIND_JMP,
			.jmp.success = lbl_done,
		};
		struct qbe_block loop_done = {
			.label = lbl_done,
			.jmp   = old_jmp,
		};
		qbe_da_append(body, loop_cond_init);
		recurse(stmt->expr_cond, M_EXPR_RVALUE, body, &last_block(body)->jmp.value, ok);
		qbe_da_append(body, loop_true);
		recurse(stmt->t_stmt, m, body, param_2, ok);
		if (stmt->expr_updt) {
			qbe_da_append(body, loop_updt);
			recurse(stmt->expr_updt, M_EXPR_RVALUE, body, &(struct qbe_value){}, ok);
		}
		qbe_da_append(body, loop_cond_cont);
		recurse(stmt->expr_cond, M_EXPR_RVALUE, body, &last_block(body)->jmp.value, ok);
		if (stmt->f_stmt) {
			qbe_da_append(body, loop_else);
			recurse(stmt->f_stmt, m, body, param_2, ok);
		}
		qbe_da_append(body, loop_done);

		return recurse(stmt->next, 0, body, param_2, ok);
	}
	case AST_NODE_EXPR_VAR:
	{
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;

		switch (m) {
		case M_NORMAL: lk_unreachable();
		case M_EXPR_LVALUE:
		{
			struct symtab *symtab = node->symtab;
			struct qbe_value dst = qbe_value_ident_sv(
				QBE_BT_WORD,
				symtab->symbol,
				.external = symtab->external,
				.ident.id = symtab->id,
				.ident.global = symtab->global
			);

			*ret = dst;
			return *ok = true;
		}
		case M_EXPR_RVALUE:
		{
			struct symtab *symtab = node->symtab;
			struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
			struct qbe_inst inst = {
				.kind = QBE_INST_KIND_LOAD,
				.dst  = *ret = dst,
				.src  = qbe_value_ident_sv(
					QBE_BT_WORD,
					symtab->symbol,
					.external = symtab->external,
					.ident.id = symtab->id,
					.ident.global = symtab->global
				),
			};
			qbe_da_append(&last_block(body)->inst, inst);
			return *ok = true;
		}

		}
		return *ok = false;
	}
	case AST_NODE_EXPR_LIT_NUM:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have literal as rvalue");

		struct qbe_value *ret = param_2;
		struct qbe_value dst = qbe_value_decimal(QBE_BT_WORD, 0);
		*ok = sv_parse_i64(node->literal.sv, &dst.constant.i64);
		*ret = dst;
		return *ok;
	}
	case AST_NODE_EXPR_CALL:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have function call as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;


		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CALL,
			.call = {
				.name.ident.prefix = node->identifier.sv,
				.name.ident.global = true,
			},
		};
		for (struct ast_node *head = node->expr; head; head = head->next) {
			struct qbe_value dst = {};
			recurse(head, m, body, &dst, ok);
			qbe_da_append(&inst.call.param, dst);
		}
		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		inst.dst = dst;

		qbe_da_append(&last_block(body)->inst, inst);

		*ret = dst;
		return *ok;
	}
	case AST_NODE_EXPR_UN_PRE_NEG:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have unary negative as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value src = {};

		recurse(node->expr, m, body, &src, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_NEG,
			.dst  = *ret = dst,
			.src  = src,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_UN_PRE_INC:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have prefix increment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};

		recurse(node->expr, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->expr, M_EXPR_RVALUE, body, &lhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_ADD,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = qbe_value_decimal(QBE_BT_WORD, 1),
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = *ret = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		return *ok;
	}
	case AST_NODE_EXPR_UN_PRE_DEC:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have prefix decrement as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};

		recurse(node->expr, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->expr, M_EXPR_RVALUE, body, &lhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_SUB,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = qbe_value_decimal(QBE_BT_WORD, 1),
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = *ret = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		return *ok;
	}
	case AST_NODE_EXPR_UN_POST_INC:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have postfix increment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};

		recurse(node->expr, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->expr, M_EXPR_RVALUE, body, &lhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_ADD,
				.dst  = src,
				.lhs  = *ret = lhs,
				.rhs  = qbe_value_decimal(QBE_BT_WORD, 1),
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		return *ok;
	}
	case AST_NODE_EXPR_UN_POST_DEC:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have postfix decrement as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};

		recurse(node->expr, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->expr, M_EXPR_RVALUE, body, &lhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_SUB,
				.dst  = src,
				.lhs  = *ret = lhs,
				.rhs  = qbe_value_decimal(QBE_BT_WORD, 1),
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = *ret = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_ASS:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {}, src = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &src, ok);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_STORE,
			.dst  = dst,
			.src  = src,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_ADD:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_ADD,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_SUB:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_SUB,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_MUL:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_MUL,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_SDIV:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_DIV,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_UDIV:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_UDIV,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_SMOD:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_REM,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_UMOD:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_UREM,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_BAND:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_BAND,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_BOR:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_BOR,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_BXOR:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_BXOR,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_XLSHIFT:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_SHL,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_SRSHIFT:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_SAR,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_COMP_URSHIFT:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {};
		struct qbe_value lhs = {};
		struct qbe_value rhs = {};

		recurse(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		const struct qbe_value src = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		const struct qbe_inst insts[] = {
			{
				.kind = QBE_INST_KIND_SHR,
				.dst  = src,
				.lhs  = lhs,
				.rhs  = rhs,
			},
			{
				.kind = QBE_INST_KIND_STORE,
				.dst  = dst,
				.src  = src,
			},
		};
		for (size_t i = 0; i < LEN(insts); i++)
			qbe_da_append(&last_block(body)->inst, insts[i]);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_ADD:
	{
		lk_assert(M_EXPR_RVALUE == m, "lvalue has not been implemented yet");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, m, body, &lhs, ok);
		recurse(node->rhs, m, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_ADD,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_SUB:
	{
		lk_assert(M_EXPR_RVALUE == m, "lvalue has not been implemented yet");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, m, body, &lhs, ok);
		recurse(node->rhs, m, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_SUB,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_MUL:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have mul as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, m, body, &lhs, ok);
		recurse(node->rhs, m, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_MUL,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_SDIV:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have signed division as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, m, body, &lhs, ok);
		recurse(node->rhs, m, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_DIV,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_UDIV:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have unsigned division as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, m, body, &lhs, ok);
		recurse(node->rhs, m, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_UDIV,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_SMOD:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have signed modulus as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, m, body, &lhs, ok);
		recurse(node->rhs, m, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_REM,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_UMOD:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have unsigned modulus as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, m, body, &lhs, ok);
		recurse(node->rhs, m, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_UREM,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_BOR:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have bitwise or as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, m, body, &lhs, ok);
		recurse(node->rhs, m, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_BOR,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_BAND:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have bitwise and as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, m, body, &lhs, ok);
		recurse(node->rhs, m, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_BAND,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_BXOR:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have bitwise xor as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, m, body, &lhs, ok);
		recurse(node->rhs, m, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_BXOR,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_LAND:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have logical and as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_jmp old_jmp = last_block(body)->jmp;

		static i32 g_land_cnt;
		g_land_cnt++;
		struct qbe_label lbl_lhs   = { .id = g_land_cnt, .name = sv_c("land.lhs")   };
		struct qbe_label lbl_rhs   = { .id = g_land_cnt, .name = sv_c("land.rhs")   };
		struct qbe_label lbl_true  = { .id = g_land_cnt, .name = sv_c("land.true")  };
		struct qbe_label lbl_false = { .id = g_land_cnt, .name = sv_c("land.false") };
		struct qbe_label lbl_done  = { .id = g_land_cnt, .name = sv_c("land.done")  };

		last_block(body)->jmp.kind    = QBE_JMP_KIND_JMP;
		last_block(body)->jmp.success = lbl_lhs;

		struct qbe_block blk_lhs = {
			.label       = lbl_lhs,
			.jmp.kind    = QBE_JMP_KIND_JNZ,
			.jmp.success = lbl_rhs,
			.jmp.failure = lbl_false,
		};
		struct qbe_block blk_rhs = {
			.label       = lbl_rhs,
			.jmp.kind    = QBE_JMP_KIND_JNZ,
			.jmp.success = lbl_true,
			.jmp.failure = lbl_false,
		};
		struct qbe_block blk_true = {
			.label       = lbl_true,
			.jmp.kind    = QBE_JMP_KIND_JMP,
			.jmp.success = lbl_done,
		};
		struct qbe_block blk_false = {
			.label       = lbl_false,
			.jmp.kind    = QBE_JMP_KIND_JMP,
			.jmp.success = lbl_done,
		};
		struct qbe_block blk_done = {
			.label = lbl_done,
			.jmp   = old_jmp,
		};

		qbe_da_append(body, blk_lhs);
		recurse(node->lhs, m, body, &last_block(body)->jmp.value, ok);
		qbe_da_append(body, blk_rhs);
		recurse(node->rhs, m, body, &last_block(body)->jmp.value, ok);
		qbe_da_append(body, blk_true);
		qbe_da_append(body, blk_false);
		qbe_da_append(body, blk_done);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind         = QBE_INST_KIND_PHI,
			.dst          = *ret = dst,
		};
		qbe_da_append(&inst.phi, ((struct qbe_phi){
			.label = lbl_true,
			.value = qbe_value_decimal(QBE_BT_WORD, 1)
		}));
		qbe_da_append(&inst.phi, ((struct qbe_phi){
			.label = lbl_false,
			.value = qbe_value_decimal(QBE_BT_WORD, 0)
		}));
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_LOR:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have logical or as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_jmp old_jmp = last_block(body)->jmp;

		static i32 g_lor_cnt;
		g_lor_cnt++;
		struct qbe_label lbl_lhs   = { .id = g_lor_cnt, .name = sv_c("lor.lhs")   };
		struct qbe_label lbl_rhs   = { .id = g_lor_cnt, .name = sv_c("lor.rhs")   };
		struct qbe_label lbl_true  = { .id = g_lor_cnt, .name = sv_c("lor.true")  };
		struct qbe_label lbl_false = { .id = g_lor_cnt, .name = sv_c("lor.false") };
		struct qbe_label lbl_done  = { .id = g_lor_cnt, .name = sv_c("lor.done")  };

		last_block(body)->jmp.kind    = QBE_JMP_KIND_JMP;
		last_block(body)->jmp.success = lbl_lhs;

		struct qbe_block blk_lhs = {
			.label       = lbl_lhs,
			.jmp.kind    = QBE_JMP_KIND_JNZ,
			.jmp.success = lbl_true,
			.jmp.failure = lbl_rhs,
		};
		struct qbe_block blk_rhs = {
			.label       = lbl_rhs,
			.jmp.kind    = QBE_JMP_KIND_JNZ,
			.jmp.success = lbl_true,
			.jmp.failure = lbl_false,
		};
		struct qbe_block blk_true = {
			.label       = lbl_true,
			.jmp.kind    = QBE_JMP_KIND_JMP,
			.jmp.success = lbl_done,
		};
		struct qbe_block blk_false = {
			.label       = lbl_false,
			.jmp.kind    = QBE_JMP_KIND_JMP,
			.jmp.success = lbl_done,
		};
		struct qbe_block blk_done = {
			.label = lbl_done,
			.jmp   = old_jmp,
		};

		qbe_da_append(body, blk_lhs);
		recurse(node->lhs, m, body, &last_block(body)->jmp.value, ok);
		qbe_da_append(body, blk_rhs);
		recurse(node->rhs, m, body, &last_block(body)->jmp.value, ok);
		qbe_da_append(body, blk_true);
		qbe_da_append(body, blk_false);
		qbe_da_append(body, blk_done);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind         = QBE_INST_KIND_PHI,
			.dst          = *ret = dst,
		};
		qbe_da_append(&inst.phi, ((struct qbe_phi){
			.label = lbl_true,
			.value = qbe_value_decimal(QBE_BT_WORD, 1)
		}));
		qbe_da_append(&inst.phi, ((struct qbe_phi){
			.label = lbl_false,
			.value = qbe_value_decimal(QBE_BT_WORD, 0)
		}));
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_EQ:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have div as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CEQ,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_NE:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have div as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CNE,
			.dst  = *ret = dst,
			.lhs  = lhs,
			.rhs  = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_SLE:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have div as rvalue");
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CSLE,
			.dst = *ret = dst,
			.lhs = lhs,
			.rhs = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_SLT:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have div as rvalue");
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CSLT,
			.dst = *ret = dst,
			.lhs = lhs,
			.rhs = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_SGE:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have div as rvalue");
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CSGE,
			.dst = *ret = dst,
			.lhs = lhs,
			.rhs = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_SGT:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have div as rvalue");
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CSGT,
			.dst = *ret = dst,
			.lhs = lhs,
			.rhs = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_ULE:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have div as rvalue");
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CULE,
			.dst = *ret = dst,
			.lhs = lhs,
			.rhs = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_ULT:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have div as rvalue");
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CULT,
			.dst = *ret = dst,
			.lhs = lhs,
			.rhs = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_UGE:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have div as rvalue");
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CUGE,
			.dst = *ret = dst,
			.lhs = lhs,
			.rhs = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_UGT:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have div as rvalue");
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CUGT,
			.dst = *ret = dst,
			.lhs = lhs,
			.rhs = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_XLSHIFT:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have left shift as rvalue");
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_SHL,
			.dst = *ret = dst,
			.lhs = lhs,
			.rhs = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_SRSHIFT:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have signed right shift as rvalue");
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_SAR,
			.dst = *ret = dst,
			.lhs = lhs,
			.rhs = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_URSHIFT:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have unsigned right shift as rvalue");
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		recurse(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_SHR,
			.dst = *ret = dst,
			.lhs = lhs,
			.rhs = rhs,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_SEQ:
	{
		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		recurse(node->lhs, m, body, &lhs, ok);
		recurse(node->rhs, m, body, &rhs, ok);

		*ret = rhs;

		return *ok;
	}

	case AST_NODE_LAST: lk_assert(false, "unreachable code");
	}

	return false;
}


