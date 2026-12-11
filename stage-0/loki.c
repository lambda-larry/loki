#include "loki.h"
#include "lex.h"
#include "qbe.h"

#include <stdio.h>
#include <inttypes.h>

#define set_recurse(func) [[maybe_unused]] typeof (func) *recurse = func;

#define last_block(body) (&(body)->data[(body)->count - 1])

static bool
analyze_symbol(struct ast_node *node, bool *ok)
{
	if (false == *ok)
		goto fail;
	if (nullptr == node)
		goto skip;

	set_recurse(analyze_symbol);

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_MODULE:
		for (struct ast_node *head = node->decl; head; head = head->next) {
			lk_assert(head->identifier.sv.s, "we always have an identifier for declaration");

			head->symtab = symtab_insert(head->identifier, true);
		}
		for (struct ast_node *head = node->decl; head; head = head->next)
			recurse(head, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_FUNC:
		symtab_reset();
		symtab_enter();
		for (struct ast_node *head = node->decl; head; head = head->next) {
			lk_assert(head->identifier.sv.s, "we always have an identifier for declaration");

			head->symtab = symtab_insert(head->identifier, false);
		}
		recurse(node->stmt, ok);
		symtab_close();
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		return *ok;
	case AST_NODE_STMT_LIST:
		symtab_enter();
		recurse(node->stmt, ok);
		symtab_close();
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_RET:
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_BREAK:
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_CONTINUE:
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_DECL_VAR:
	{
		struct symtab *symtab = {};
		if (symtab_find_scope_local(node->identifier.sv, &symtab)) {
			diag_error(node->identifier, "variable {} already declared");
			diag_note(symtab->token, "duplicated declaration is here");
			goto fail;
		} else {
			node->symtab = symtab_insert(node->identifier, false);
		}
		recurse(node->next, ok);
		return *ok;
	}
	case AST_NODE_STMT_EXPR:
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_IF:
	{
		recurse(node->expr_cond, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
		return *ok;
	}
	case AST_NODE_STMT_LOOP:
	{
		recurse(node->expr_cond, ok);
		recurse(node->expr_updt, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
		return *ok;
	}
	case AST_NODE_EXPR_VAR:
	{
		if (!symtab_find_scope_full(node->identifier.sv, &node->symtab)) {
			diag_error(node->identifier, "variable {} not declared");
			goto fail;
		}
		goto ok;
	}
	case AST_NODE_EXPR_LIT_NUM:
		goto ok;
	case AST_NODE_EXPR_CALL:
		if (!symtab_find_scope_full(node->identifier.sv, &node->symtab)) {
			diag_error(node->identifier, "function {} not declared");
			goto fail;
		}
		for (struct ast_node *head = node->expr; head; head = head->next)
			recurse(head, ok);
		return *ok;
	case AST_NODE_EXPR_UN_NEG:
		return recurse(node->expr, ok);

	case AST_NODE_EXPR_BIN_ASS:
	case AST_NODE_EXPR_BIN_ADD:
	case AST_NODE_EXPR_BIN_SUB:
	case AST_NODE_EXPR_BIN_MUL:
	case AST_NODE_EXPR_BIN_DIV:
	case AST_NODE_EXPR_BIN_BAND:
	case AST_NODE_EXPR_BIN_BOR:
	case AST_NODE_EXPR_BIN_BXOR:
	case AST_NODE_EXPR_BIN_LAND:
	case AST_NODE_EXPR_BIN_LOR:
	case AST_NODE_EXPR_BIN_EQ:
	case AST_NODE_EXPR_BIN_NE:
	case AST_NODE_EXPR_BIN_SLE:
	case AST_NODE_EXPR_BIN_SLT:
	case AST_NODE_EXPR_BIN_SGE:
	case AST_NODE_EXPR_BIN_SGT:
	case AST_NODE_EXPR_BIN_ULE:
	case AST_NODE_EXPR_BIN_ULT:
	case AST_NODE_EXPR_BIN_UGE:
	case AST_NODE_EXPR_BIN_UGT:
		recurse(node->lhs, ok);
		recurse(node->rhs, ok);
		return *ok;
	case AST_NODE_LAST: lk_assert(false, "unreachable code");
	}
	lk_unreachable();
ok:
	return *ok = true;
fail:
	return *ok = false;
skip:
	return *ok;
}

static bool
analyze_loop(struct ast_node *node, struct ast_node *ctx, bool *ok)
{
	if (false == *ok)
		goto fail;
	if (nullptr == node)
		goto skip;

	set_recurse(analyze_loop);

	static i32 g_loop_cnt;

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_MODULE:
		for (struct ast_node *head = node->decl; head; head = head->next)
			recurse(head, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_DECL_FUNC:
		g_loop_cnt = 0;
		recurse(node->stmt, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		return *ok;
	case AST_NODE_STMT_LIST:
		recurse(node->stmt, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_RET:
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_BREAK:
		if (nullptr == ctx) {
			struct token token = {};
			lex(&node->lex_begin, &token);
			diag_error(token, "cannot use break outside of loop");
			goto fail;
		} else {
			node->loop = ctx;
		}
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_CONTINUE:
		if (nullptr == ctx) {
			struct token token = {};
			lex(&node->lex_begin, &token);
			diag_error(token, "cannot use continue outside of loop");
			goto fail;
		} else {
			node->loop = ctx;
		}
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_DECL_VAR:
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_EXPR:
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_IF:
		recurse(node->t_stmt, ctx, ok);
		recurse(node->f_stmt, ctx, ok);
		recurse(node->next, ctx, ok);
		return *ok;
	case AST_NODE_STMT_LOOP:
		node->id = ++g_loop_cnt;
		recurse(node->t_stmt, node, ok);
		recurse(node->f_stmt, node, ok);
		recurse(node->next,   ctx,  ok);
		return *ok;
	default:
		return *ok;
	case AST_NODE_LAST: lk_assert(false, "unreachable code");
	}
	lk_unreachable();
ok:
	return *ok = true;
fail:
	return *ok = false;
skip:
	return *ok;
}

static bool
analyze_typecheck(struct ast_node *node, bool *ok)
{
	if (false == *ok)
		goto fail;
	if (nullptr == node)
		goto skip;

	set_recurse(analyze_typecheck);

	switch (node->kind) {
	case AST_NODE_NONE: lk_assert(false, "unreachable code");
	case AST_NODE_MODULE:
		for (struct ast_node *head = node->decl; head; head = head->next) {
			lk_assert(head->identifier.sv.s, "we always have an identifier for declaration");

			head->symtab->type.kind        = T_FUNC;
			head->symtab->type.param_count = 0;
			for (struct ast_node *hd = head->decl; hd; hd = hd->next)
				head->symtab->type.param_count++;
		}
		for (struct ast_node *head = node->decl; head; head = head->next)
			recurse(head, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_FUNC:
		recurse(node->decl, ok);
		recurse(node->stmt, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_DECL_FUNC_PARAM:
		node->symtab->type.kind = T_I32;
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_LIST:
		recurse(node->stmt, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_RET:
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_BREAK:
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_CONTINUE:
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_DECL_VAR:
		node->symtab->type.kind = T_I32;
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_EXPR:
		recurse(node->expr, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_IF:
		recurse(node->expr_cond, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_STMT_LOOP:
		recurse(node->expr_cond, ok);
		recurse(node->expr_updt, ok);
		recurse(node->t_stmt, ok);
		recurse(node->f_stmt, ok);
		recurse(node->next, ok);
		return *ok;
	case AST_NODE_EXPR_VAR:
		if (T_FUNC == node->symtab->type.kind) {
			diag_error(node->identifier, "function {} used as integer");
			goto fail;
		}
		return *ok;
	case AST_NODE_EXPR_LIT_NUM:
		return *ok;
	case AST_NODE_EXPR_CALL:
	{
		if (T_FUNC != node->symtab->type.kind) {
			diag_error(node->symtab->token, "identifier {} expected to be a function, got int");
			goto fail;
		}
		u32 param_count = 0;
		for (struct ast_node *head = node->expr; head; head = head->next)
			param_count++;
		if (param_count != node->symtab->type.param_count) {
			diag_error(
				node->identifier,
				"mismatch parameter count, expected %u, got %u",
				node->symtab->type.param_count,
				param_count
			);
			diag_note(node->symtab->token, "declared here");
			goto fail;
		}
		for (struct ast_node *head = node->expr; head; head = head->next)
			recurse(head, ok);
		return *ok;
	}
	case AST_NODE_EXPR_UN_NEG:
		recurse(node->expr, ok);
		return *ok;
	case AST_NODE_EXPR_BIN_ASS:
	case AST_NODE_EXPR_BIN_ADD:
	case AST_NODE_EXPR_BIN_SUB:
	case AST_NODE_EXPR_BIN_MUL:
	case AST_NODE_EXPR_BIN_DIV:
	case AST_NODE_EXPR_BIN_BAND:
	case AST_NODE_EXPR_BIN_BOR:
	case AST_NODE_EXPR_BIN_BXOR:
	case AST_NODE_EXPR_BIN_LAND:
	case AST_NODE_EXPR_BIN_LOR:
	case AST_NODE_EXPR_BIN_EQ:
	case AST_NODE_EXPR_BIN_NE:
	case AST_NODE_EXPR_BIN_SLE:
	case AST_NODE_EXPR_BIN_SLT:
	case AST_NODE_EXPR_BIN_SGE:
	case AST_NODE_EXPR_BIN_SGT:
	case AST_NODE_EXPR_BIN_ULE:
	case AST_NODE_EXPR_BIN_ULT:
	case AST_NODE_EXPR_BIN_UGE:
	case AST_NODE_EXPR_BIN_UGT:
		recurse(node->lhs, ok);
		recurse(node->rhs, ok);
		return *ok;
	case AST_NODE_LAST: lk_assert(false, "unreachable code");

	}

ok:
	return *ok = true;
fail:
	return *ok = false;
skip:
	return *ok;
}

static bool
ast_emit_qbe(struct ast_node *node, i32 mode, void *param_1, void *param_2, bool *ok)
{
	if (nullptr == node)
		return *ok;

	if (false == *ok)
		return *ok;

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
		lk_assert(false, "not handled yet");
	}
	case AST_NODE_DECL_FUNC:
	{
		struct qbe_function *func = param_1;
		*func = (struct qbe_function){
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
			qbe_da_append(&func->params, param);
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
		qbe_da_append(&func->body, blk_start);

		struct qbe_block blk_body = {
			 .label.name = sv_c("body"),
			 .jmp.kind   = QBE_JMP_KIND_RET,
		};
		qbe_da_append(&func->body, blk_body);


		return ast_emit_qbe(node->stmt, m, &func->body, param_2, ok);
	}
	case AST_NODE_DECL_FUNC_PARAM:
		return *ok;
	case AST_NODE_STMT_LIST:
	{
		struct ast_node *stmt = node;
		qbe_da(struct qbe_block) *body = param_1;
		ast_emit_qbe(stmt->stmt, 0, body, param_2, ok);
		return ast_emit_qbe(stmt->next, 0, body, param_2, ok);
	}
	case AST_NODE_STMT_RET:
	{
		log_todo("append more blocks");

		struct ast_node *stmt = node;
		qbe_da(struct qbe_block) *body = param_1;

		last_block(body)->jmp.kind = QBE_JMP_KIND_RET;

		ast_emit_qbe(stmt->expr, M_EXPR_RVALUE, body, &last_block(body)->jmp.value, ok);

		return ast_emit_qbe(stmt->next, 0, body, param_2, ok);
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

		return ast_emit_qbe(stmt->next, 0, body, param_2, ok);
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

		return ast_emit_qbe(stmt->next, 0, body, param_2, ok);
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
			if (ast_emit_qbe(stmt->expr, M_EXPR_RVALUE, body, &src, ok)) {
				struct qbe_inst inst = {
					.kind = QBE_INST_KIND_STORE,
					.dst  = dst,
					.src  = src,
				};
				qbe_da_append(&last_block(body)->inst, inst);
			}
		}

		return ast_emit_qbe(stmt->next, 0, body, param_2, ok);
	}
	case AST_NODE_STMT_EXPR:
	{
		struct ast_node *stmt = node;
		qbe_da(struct qbe_block) *body = param_1;

		ast_emit_qbe(stmt->expr, M_EXPR_RVALUE, body, &(struct qbe_value){}, ok);

		return ast_emit_qbe(stmt->next, 0, body, param_2, ok);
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
		ast_emit_qbe(stmt->expr_cond, M_EXPR_RVALUE, body, &last_block(body)->jmp.value, ok);

		qbe_da_append(body, if_true);
		ast_emit_qbe(stmt->t_stmt, m, body, param_2, ok);
		if (stmt->f_stmt) {
			qbe_da_append(body, if_else);
			ast_emit_qbe(stmt->f_stmt, m, body, param_2, ok);
		}
		qbe_da_append(body, if_done);

		return ast_emit_qbe(stmt->next, 0, body, param_2, ok);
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
		ast_emit_qbe(stmt->expr_cond, M_EXPR_RVALUE, body, &last_block(body)->jmp.value, ok);
		qbe_da_append(body, loop_true);
		ast_emit_qbe(stmt->t_stmt, m, body, param_2, ok);
		if (stmt->expr_updt) {
			qbe_da_append(body, loop_updt);
			ast_emit_qbe(stmt->expr_updt, M_EXPR_RVALUE, body, &(struct qbe_value){}, ok);
		}
		qbe_da_append(body, loop_cond_cont);
		ast_emit_qbe(stmt->expr_cond, M_EXPR_RVALUE, body, &last_block(body)->jmp.value, ok);
		if (stmt->f_stmt) {
			qbe_da_append(body, loop_else);
			ast_emit_qbe(stmt->f_stmt, m, body, param_2, ok);
		}
		qbe_da_append(body, loop_done);

		return ast_emit_qbe(stmt->next, 0, body, param_2, ok);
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
			struct qbe_value dst = qbe_value_ident_sv(QBE_BT_WORD, symtab->symbol, .ident.id = symtab->id);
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
				.src  = qbe_value_ident_sv(QBE_BT_WORD, symtab->symbol, .ident.id = symtab->id),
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
		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);


		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_CALL,
			.dst  = dst,
			.call = {
				.name.ident.prefix = node->identifier.sv,
				.name.ident.global = true,
			},
		};
		for (struct ast_node *head = node->expr; head; head = head->next) {
			ast_emit_qbe(head, m, body, &dst, ok);
			qbe_da_append(&inst.call.param, dst);
		}

		qbe_da_append(&last_block(body)->inst, inst);

		*ret = dst;
		return *ok;
	}
	case AST_NODE_EXPR_UN_NEG:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have unary negative as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value src = {};

		ast_emit_qbe(node->expr, m, body, &src, ok);

		struct qbe_value dst = qbe_value_ident_id(QBE_BT_WORD, ++g_dst_id);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_NEG,
			.dst  = *ret = dst,
			.src  = src,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		return *ok;
	}
	case AST_NODE_EXPR_BIN_ASS:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have assignment as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value dst = {}, src = {};

		ast_emit_qbe(node->lhs, M_EXPR_LVALUE, body, &dst, ok);
		ast_emit_qbe(node->rhs, M_EXPR_RVALUE, body, &src, ok);
		struct qbe_inst inst = {
			.kind = QBE_INST_KIND_STORE,
			.dst  = dst,
			.src  = src,
		};
		qbe_da_append(&last_block(body)->inst, inst);

		*ret = src;

		return *ok;
	}
	case AST_NODE_EXPR_BIN_ADD:
	{
		lk_assert(M_EXPR_RVALUE == m, "lvalue has not been implemented yet");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		ast_emit_qbe(node->lhs, m, body, &lhs, ok);
		ast_emit_qbe(node->rhs, m, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, m, body, &lhs, ok);
		ast_emit_qbe(node->rhs, m, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, m, body, &lhs, ok);
		ast_emit_qbe(node->rhs, m, body, &rhs, ok);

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
	case AST_NODE_EXPR_BIN_DIV:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have div as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		ast_emit_qbe(node->lhs, m, body, &lhs, ok);
		ast_emit_qbe(node->rhs, m, body, &rhs, ok);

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
	case AST_NODE_EXPR_BIN_BOR:
	{
		lk_assert(M_EXPR_RVALUE == m, "can only have bitwise or as rvalue");

		qbe_da(struct qbe_block) *body = param_1;
		struct qbe_value *ret = param_2;
		struct qbe_value lhs = {}, rhs = {};

		ast_emit_qbe(node->lhs, m, body, &lhs, ok);
		ast_emit_qbe(node->rhs, m, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, m, body, &lhs, ok);
		ast_emit_qbe(node->rhs, m, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, m, body, &lhs, ok);
		ast_emit_qbe(node->rhs, m, body, &rhs, ok);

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
		ast_emit_qbe(node->lhs, m, body, &last_block(body)->jmp.value, ok);
		qbe_da_append(body, blk_rhs);
		ast_emit_qbe(node->rhs, m, body, &last_block(body)->jmp.value, ok);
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
		ast_emit_qbe(node->lhs, m, body, &last_block(body)->jmp.value, ok);
		qbe_da_append(body, blk_rhs);
		ast_emit_qbe(node->rhs, m, body, &last_block(body)->jmp.value, ok);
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

		ast_emit_qbe(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		ast_emit_qbe(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		ast_emit_qbe(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		ast_emit_qbe(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		ast_emit_qbe(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		ast_emit_qbe(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		ast_emit_qbe(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		ast_emit_qbe(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		ast_emit_qbe(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		ast_emit_qbe(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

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

		ast_emit_qbe(node->lhs, M_EXPR_RVALUE, body, &lhs, ok);
		ast_emit_qbe(node->rhs, M_EXPR_RVALUE, body, &rhs, ok);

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

	case AST_NODE_LAST: lk_assert(false, "unreachable code");
	}

	return false;
}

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
	if (!analyze_typecheck(ast_module, &(bool){true}))
		return 5;
	// }}}

	// {{{ QBE

	log_info("emiting");
	struct module {
		qbe_da(struct qbe_function) funcs;
	};

	struct module module = {};

	for (struct ast_node *head = ast_module->decl; head; head = head->next) {
		if (!head->stmt)
			continue;

		struct qbe_function func = {};
		if (!ast_emit_qbe(head, 0, &func, nullptr, &(bool){true}))
			return 4;
		qbe_da_append(&module.funcs, func);
	}

	// }}}

	// {{{ emit asm
	FILE *f = stdout;
	for (size_t i = 0; i < module.funcs.count; i++)
		qbe_emit_func(f, &module.funcs.data[i]);
	fclose(f);

	// }}}

	log_info("success");
	log_fini();

	return 0;
}
