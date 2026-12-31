// Written by ps2_interpreter_gen from the recompiler's own translation. Do not edit.
switch (raw >> 26)
{
case 0:
switch (raw & 63u)
{
case 0:
    SET_GPR_S32(ctx, op_rd, (int32_t)SLL32(GPR_U32(ctx, op_rt), op_sa));
    break;
case 2:
    SET_GPR_S32(ctx, op_rd, (int32_t)SRL32(GPR_U32(ctx, op_rt), op_sa));
    break;
case 3:
    SET_GPR_S32(ctx, op_rd, SRA32(GPR_S32(ctx, op_rt), op_sa));
    break;
case 4:
    SET_GPR_S32(ctx, op_rd, (int32_t)SLL32(GPR_U32(ctx, op_rt), GPR_U32(ctx, op_rs) & 0x1F));
    break;
case 6:
    SET_GPR_S32(ctx, op_rd, (int32_t)SRL32(GPR_U32(ctx, op_rt), GPR_U32(ctx, op_rs) & 0x1F));
    break;
case 7:
    SET_GPR_S32(ctx, op_rd, SRA32(GPR_S32(ctx, op_rt), GPR_U32(ctx, op_rs) & 0x1F));
    break;
case 10:
    if (GPR_U64(ctx, op_rt) == 0) SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rs));
    break;
case 11:
    if (GPR_U64(ctx, op_rt) != 0) SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rs));
    break;
case 15:
    

    break;
case 16:
    SET_GPR_U64(ctx, op_rd, ctx->hi);
    break;
case 17:
    ctx->hi = GPR_U64(ctx, op_rs);
    break;
case 18:
    SET_GPR_U64(ctx, op_rd, ctx->lo);
    break;
case 19:
    ctx->lo = GPR_U64(ctx, op_rs);
    break;
case 20:
    SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rt) << (GPR_U32(ctx, op_rs) & 0x3F));
    break;
case 22:
    SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rt) >> (GPR_U32(ctx, op_rs) & 0x3F));
    break;
case 23:
    SET_GPR_S64(ctx, op_rd, GPR_S64(ctx, op_rt) >> (GPR_U32(ctx, op_rs) & 0x3F));
    break;
case 24:
    { int64_t result = (int64_t)GPR_S32(ctx, op_rs) * (int64_t)GPR_S32(ctx, op_rt); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); SET_GPR_S32(ctx, op_rd, (int32_t)result); }
    break;
case 25:
    { uint64_t result = (uint64_t)GPR_U32(ctx, op_rs) * (uint64_t)GPR_U32(ctx, op_rt); ctx->lo = (uint64_t)(int64_t)(int32_t)result; ctx->hi = (uint64_t)(int64_t)(int32_t)(result >> 32); SET_GPR_S32(ctx, op_rd, (int32_t)result); }
    break;
case 26:
    { int32_t divisor = GPR_S32(ctx, op_rt);    int32_t dividend = GPR_S32(ctx, op_rs);    if (divisor != 0) {        if (divisor == -1 && dividend == INT32_MIN) {            ctx->lo = (uint64_t)(int64_t)INT32_MIN; ctx->hi = 0;        } else {            ctx->lo = (uint64_t)(int64_t)(dividend / divisor);            ctx->hi = (uint64_t)(int64_t)(dividend % divisor);        }    } else {        ctx->lo = (dividend < 0) ? 1ull : 0xFFFFFFFFFFFFFFFFull; ctx->hi = (uint64_t)(int64_t)dividend;    } }
    break;
case 27:
    { uint32_t divisor = GPR_U32(ctx, op_rt); if (divisor != 0) { ctx->lo = (uint64_t)(int64_t)(int32_t)(GPR_U32(ctx, op_rs) / divisor); ctx->hi = (uint64_t)(int64_t)(int32_t)(GPR_U32(ctx, op_rs) % divisor); } else { ctx->lo = 0xFFFFFFFFFFFFFFFFull; ctx->hi = (uint64_t)(int64_t)(int32_t)GPR_U32(ctx,op_rs); } }
    break;
case 32:
    {     int32_t rs_val = GPR_S32(ctx, op_rs);     int32_t rt_val = GPR_S32(ctx, op_rt);     int64_t result = (int64_t)rs_val + (int64_t)rt_val;     if (result > INT32_MAX || result < INT32_MIN) {         runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW);     } else {         SET_GPR_S32(ctx, op_rd, (int32_t)result);     } }
    break;
case 33:
    SET_GPR_S32(ctx, op_rd, (int32_t)ADD32(GPR_U32(ctx, op_rs), GPR_U32(ctx, op_rt)));
    break;
case 34:
    { uint32_t tmp; bool ov; SUB32_OV(GPR_U32(ctx, op_rs), GPR_U32(ctx, op_rt), tmp, ov); if (ov) runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW); else SET_GPR_S32(ctx, op_rd, (int32_t)tmp); }
    break;
case 35:
    SET_GPR_S32(ctx, op_rd, (int32_t)SUB32(GPR_U32(ctx, op_rs), GPR_U32(ctx, op_rt)));
    break;
case 36:
    SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rs) & GPR_U64(ctx, op_rt));
    break;
case 37:
    SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rs) | GPR_U64(ctx, op_rt));
    break;
case 38:
    SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rs) ^ GPR_U64(ctx, op_rt));
    break;
case 39:
    SET_GPR_U64(ctx, op_rd, ~(GPR_U64(ctx, op_rs) | GPR_U64(ctx, op_rt)));
    break;
case 40:
    SET_GPR_U32(ctx, op_rd, ctx->sa);
    break;
case 41:
    ctx->sa = GPR_U32(ctx, op_rs) & 0xFu;
    break;
case 42:
    SET_GPR_U64(ctx, op_rd, ((int64_t)GPR_S64(ctx, op_rs) < (int64_t)GPR_S64(ctx, op_rt)) ? 1 : 0);
    break;
case 43:
    SET_GPR_U64(ctx, op_rd, ((uint64_t)GPR_U64(ctx, op_rs) < (uint64_t)GPR_U64(ctx, op_rt)) ? 1 : 0);
    break;
case 44:
    { int64_t a = (int64_t)GPR_S64(ctx, op_rs); int64_t b = (int64_t)GPR_S64(ctx, op_rt); int64_t r = a + b; if (((a ^ b) >= 0) && ((a ^ r) < 0)) runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW); else SET_GPR_S64(ctx, op_rd, r); }
    break;
case 45:
    SET_GPR_U64(ctx, op_rd, (uint64_t)GPR_U64(ctx, op_rs) + (uint64_t)GPR_U64(ctx, op_rt));
    break;
case 46:
    { int64_t a = (int64_t)GPR_S64(ctx, op_rs); int64_t b = (int64_t)GPR_S64(ctx, op_rt); int64_t r = a - b; if (((a ^ b) < 0) && ((a ^ r) < 0)) runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW); else SET_GPR_S64(ctx, op_rd, r); }
    break;
case 47:
    SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rs) - GPR_U64(ctx, op_rt));
    break;
case 48:
    if (GPR_S64(ctx, op_rs) >= GPR_S64(ctx, op_rt)) { runtime->handleTrap(rdram, ctx); }
    break;
case 49:
    if (GPR_U64(ctx, op_rs) >= GPR_U64(ctx, op_rt)) { runtime->handleTrap(rdram, ctx); }
    break;
case 50:
    if (GPR_S64(ctx, op_rs) < GPR_S64(ctx, op_rt)) { runtime->handleTrap(rdram, ctx); }
    break;
case 51:
    if (GPR_U64(ctx, op_rs) < GPR_U64(ctx, op_rt)) { runtime->handleTrap(rdram, ctx); }
    break;
case 52:
    if (GPR_U64(ctx, op_rs) == GPR_U64(ctx, op_rt)) { runtime->handleTrap(rdram, ctx); }
    break;
case 54:
    if (GPR_U64(ctx, op_rs) != GPR_U64(ctx, op_rt)) { runtime->handleTrap(rdram, ctx); }
    break;
case 56:
    SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rt) << op_sa);
    break;
case 58:
    SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rt) >> op_sa);
    break;
case 59:
    SET_GPR_S64(ctx, op_rd, GPR_S64(ctx, op_rt) >> op_sa);
    break;
case 60:
    SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rt) << (32 + op_sa));
    break;
case 62:
    SET_GPR_U64(ctx, op_rd, GPR_U64(ctx, op_rt) >> (32 + op_sa));
    break;
case 63:
    SET_GPR_S64(ctx, op_rd, GPR_S64(ctx, op_rt) >> (32 + op_sa));
    break;
default:
    known = false;
}
break;
case 1:
switch (op_rt)
{
case 0:
    
    break;
case 1:
    
    break;
case 2:
    
    break;
case 3:
    
    break;
case 8:
    if (GPR_S64(ctx, op_rs) >= (int64_t)(int32_t)op_simm) { runtime->handleTrap(rdram, ctx); }
    break;
case 9:
    if (GPR_U64(ctx, op_rs) >= (uint64_t)(int64_t)(int32_t)op_simm) { runtime->handleTrap(rdram, ctx); }
    break;
case 10:
    if (GPR_S64(ctx, op_rs) < (int64_t)(int32_t)op_simm) { runtime->handleTrap(rdram, ctx); }
    break;
case 11:
    if (GPR_U64(ctx, op_rs) < (uint64_t)(int64_t)(int32_t)op_simm) { runtime->handleTrap(rdram, ctx); }
    break;
case 12:
    if (GPR_S64(ctx, op_rs) == (int64_t)(int32_t)op_simm) { runtime->handleTrap(rdram, ctx); }
    break;
case 14:
    if (GPR_S64(ctx, op_rs) != (int64_t)(int32_t)op_simm) { runtime->handleTrap(rdram, ctx); }
    break;
case 16:
    
    break;
case 17:
    
    break;
case 18:
    
    break;
case 19:
    
    break;
case 24:
    ctx->sa = (GPR_U32(ctx, op_rs) ^ (uint32_t)op_simm) & 0xFu;
    break;
case 25:
    ctx->sa = ((GPR_U32(ctx, op_rs) ^ (uint32_t)op_simm) & 0x7u) << 1;
    break;
default:
    known = false;
}
break;
case 8:
    { uint32_t tmp; bool ov; ADD32_OV(GPR_U32(ctx, op_rs), (int32_t)op_simm, tmp, ov); if (ov) runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW); else SET_GPR_S32(ctx, op_rt, (int32_t)tmp); }
    break;
case 9:
    SET_GPR_S32(ctx, op_rt, (int32_t)ADD32(GPR_U32(ctx, op_rs), op_simm));
    break;
case 10:
    SET_GPR_U64(ctx, op_rt, ((int64_t)GPR_S64(ctx, op_rs) < (int64_t)(int32_t)op_simm) ? 1 : 0);
    break;
case 11:
    SET_GPR_U64(ctx, op_rt, ((uint64_t)GPR_U64(ctx, op_rs) < (uint64_t)(int64_t)(int32_t)op_simm) ? 1 : 0);
    break;
case 12:
    SET_GPR_U64(ctx, op_rt, GPR_U64(ctx, op_rs) & (uint64_t)(uint16_t)op_imm);
    break;
case 13:
    SET_GPR_U64(ctx, op_rt, GPR_U64(ctx, op_rs) | (uint64_t)(uint16_t)op_imm);
    break;
case 14:
    SET_GPR_U64(ctx, op_rt, GPR_U64(ctx, op_rs) ^ (uint64_t)(uint16_t)op_imm);
    break;
case 15:
    SET_GPR_S32(ctx, op_rt, (int32_t)((uint32_t)op_imm << 16));
    break;
case 16:
switch (op_rs)
{
case 0:
switch (op_rd)
{
case 0:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_index);
    break;
case 1:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_random);
    break;
case 2:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_entrylo0);
    break;
case 3:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_entrylo1);
    break;
case 4:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_context);
    break;
case 5:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_pagemask);
    break;
case 6:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_wired);
    break;
case 7:
    SET_GPR_S32(ctx, op_rt, 0);  
    break;
case 8:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_badvaddr);
    break;
case 9:
    SET_GPR_S32(ctx, op_rt, (int32_t)runtime->readCop0Count());
    break;
case 10:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_entryhi);
    break;
case 11:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_compare);
    break;
case 12:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_status);
    break;
case 13:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_cause);
    break;
case 14:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_epc);
    break;
case 15:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_prid);
    break;
case 16:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_config);
    break;
case 17:
    SET_GPR_S32(ctx, op_rt, 0);  
    break;
case 18:
    SET_GPR_S32(ctx, op_rt, 0);  
    break;
case 19:
    SET_GPR_S32(ctx, op_rt, 0);  
    break;
case 20:
    SET_GPR_S32(ctx, op_rt, 0);  
    break;
case 21:
    SET_GPR_S32(ctx, op_rt, 0);  
    break;
case 22:
    SET_GPR_S32(ctx, op_rt, 0);  
    break;
case 23:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_badpaddr);
    break;
case 24:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_debug);
    break;
case 25:
    SET_GPR_S32(ctx, op_rt, (int32_t)runtime->readPerformance(op_imm));
    break;
case 26:
    SET_GPR_S32(ctx, op_rt, 0);  
    break;
case 27:
    SET_GPR_S32(ctx, op_rt, 0);  
    break;
case 28:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_taglo);
    break;
case 29:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_taghi);
    break;
case 30:
    SET_GPR_S32(ctx, op_rt, (int32_t)ctx->cop0_errorepc);
    break;
case 31:
    SET_GPR_S32(ctx, op_rt, 0);  
    break;
default:
    known = false;
}
break;
case 4:
switch (op_rd)
{
case 0:
    ctx->cop0_index = GPR_U32(ctx, op_rt) & 0x3F;
    break;
case 1:
    
    break;
case 2:
    ctx->cop0_entrylo0 = GPR_U32(ctx, op_rt) & 0x3FFFFFFF;
    break;
case 3:
    ctx->cop0_entrylo1 = GPR_U32(ctx, op_rt) & 0x3FFFFFFF;
    break;
case 4:
    ctx->cop0_context = (ctx->cop0_context & 0xFF800000) | (GPR_U32(ctx, op_rt) & 0x7FFFFF);
    break;
case 5:
    ctx->cop0_pagemask = GPR_U32(ctx, op_rt) & 0x01FFE000;
    break;
case 6:
    ctx->cop0_wired = GPR_U32(ctx, op_rt) & 0x3F; ctx->cop0_random = 47;
    break;
case 7:
    
    break;
case 8:
    
    break;
case 9:
    runtime->writeCop0Count(GPR_U32(ctx, op_rt));
    break;
case 10:
    ctx->cop0_entryhi = GPR_U32(ctx, op_rt) & 0xC00000FF;
    break;
case 11:
    ctx->cop0_compare = GPR_U32(ctx, op_rt); ctx->cop0_cause &= ~0x8000;
    break;
case 12:
    ctx->cop0_status = GPR_U32(ctx, op_rt) & 0xFF57FFFF;
    break;
case 13:
    ctx->cop0_cause = (ctx->cop0_cause & ~0x00000300) | (GPR_U32(ctx, op_rt) & 0x00000300);
    break;
case 14:
    ctx->cop0_epc = GPR_U32(ctx, op_rt);
    break;
case 15:
    
    break;
case 16:
    ctx->cop0_config = (ctx->cop0_config & ~0x7) | (GPR_U32(ctx, op_rt) & 0x7);
    break;
case 17:
    
    break;
case 18:
    
    break;
case 19:
    
    break;
case 20:
    
    break;
case 21:
    
    break;
case 22:
    
    break;
case 23:
    
    break;
case 24:
    ctx->cop0_debug = GPR_U32(ctx, op_rt);
    break;
case 25:
    runtime->writePerformance(op_imm, GPR_U32(ctx, op_rt));
    break;
case 26:
    
    break;
case 27:
    
    break;
case 28:
    ctx->cop0_taglo = GPR_U32(ctx, op_rt);
    break;
case 29:
    ctx->cop0_taghi = GPR_U32(ctx, op_rt);
    break;
case 30:
    ctx->cop0_errorepc = GPR_U32(ctx, op_rt);
    break;
case 31:
    
    break;
default:
    known = false;
}
break;
case 16:
switch (raw & 63u)
{
case 1:
    runtime->handleTLBR(rdram, ctx);
    break;
case 2:
    runtime->handleTLBWI(rdram, ctx);
    break;
case 6:
    runtime->handleTLBWR(rdram, ctx);
    break;
case 8:
    runtime->handleTLBP(rdram, ctx);
    break;
case 56:
    ctx->cop0_status |= 0x10000; 
    break;
case 57:
    ctx->cop0_status &= ~0x10000; 
    break;
default:
    known = false;
}
break;
default:
    known = false;
}
break;
case 17:
switch (op_rs)
{
case 0:
    { uint32_t bits; std::memcpy(&bits, &ctx->f[op_rd], sizeof(bits)); SET_GPR_U32(ctx, op_rt, bits); }
    break;
case 4:
    { uint32_t bits = GPR_U32(ctx, op_rt); std::memcpy(&ctx->f[op_rd], &bits, sizeof(bits)); }
    break;
case 2:
switch (op_rd)
{
case 0:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(0u, ctx->fcr31));
    break;
case 1:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(1u, ctx->fcr31));
    break;
case 2:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(2u, ctx->fcr31));
    break;
case 3:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(3u, ctx->fcr31));
    break;
case 4:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(4u, ctx->fcr31));
    break;
case 5:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(5u, ctx->fcr31));
    break;
case 6:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(6u, ctx->fcr31));
    break;
case 7:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(7u, ctx->fcr31));
    break;
case 8:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(8u, ctx->fcr31));
    break;
case 9:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(9u, ctx->fcr31));
    break;
case 10:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(10u, ctx->fcr31));
    break;
case 11:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(11u, ctx->fcr31));
    break;
case 12:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(12u, ctx->fcr31));
    break;
case 13:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(13u, ctx->fcr31));
    break;
case 14:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(14u, ctx->fcr31));
    break;
case 15:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(15u, ctx->fcr31));
    break;
case 16:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(16u, ctx->fcr31));
    break;
case 17:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(17u, ctx->fcr31));
    break;
case 18:
switch (op_rt)
{
case 0:
    SET_GPR_U32(ctx, 0, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 1:
    SET_GPR_U32(ctx, 1, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 2:
    SET_GPR_U32(ctx, 2, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 3:
    SET_GPR_U32(ctx, 3, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 4:
    SET_GPR_U32(ctx, 4, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 5:
    SET_GPR_U32(ctx, 5, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 6:
    SET_GPR_U32(ctx, 6, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 7:
    SET_GPR_U32(ctx, 7, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 8:
    SET_GPR_U32(ctx, 8, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 9:
    SET_GPR_U32(ctx, 9, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 10:
    SET_GPR_U32(ctx, 10, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 11:
    SET_GPR_U32(ctx, 11, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 12:
    SET_GPR_U32(ctx, 12, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 13:
    SET_GPR_U32(ctx, 13, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 14:
    SET_GPR_U32(ctx, 14, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 15:
    SET_GPR_U32(ctx, 15, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 16:
    SET_GPR_U32(ctx, 16, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 17:
    SET_GPR_U32(ctx, 17, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 18:
    SET_GPR_U32(ctx, 18, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 19:
    SET_GPR_U32(ctx, 19, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 20:
    SET_GPR_U32(ctx, 20, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 21:
    SET_GPR_U32(ctx, 21, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 22:
    SET_GPR_U32(ctx, 22, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 23:
    SET_GPR_U32(ctx, 23, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 24:
    SET_GPR_U32(ctx, 24, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 25:
    SET_GPR_U32(ctx, 25, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 26:
    SET_GPR_U32(ctx, 26, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 27:
    SET_GPR_U32(ctx, 27, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 28:
    SET_GPR_U32(ctx, 28, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 29:
    SET_GPR_U32(ctx, 29, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 30:
    SET_GPR_U32(ctx, 30, ps2_fcr_read(18u, ctx->fcr31));
    break;
case 31:
    SET_GPR_U32(ctx, 31, ps2_fcr_read(18u, ctx->fcr31));
    break;
default:
    known = false;
}
break;
case 19:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(19u, ctx->fcr31));
    break;
case 20:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(20u, ctx->fcr31));
    break;
case 21:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(21u, ctx->fcr31));
    break;
case 22:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(22u, ctx->fcr31));
    break;
case 23:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(23u, ctx->fcr31));
    break;
case 24:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(24u, ctx->fcr31));
    break;
case 25:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(25u, ctx->fcr31));
    break;
case 26:
switch (op_rt)
{
case 0:
    SET_GPR_U32(ctx, 0, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 1:
    SET_GPR_U32(ctx, 1, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 2:
    SET_GPR_U32(ctx, 2, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 3:
    SET_GPR_U32(ctx, 3, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 4:
    SET_GPR_U32(ctx, 4, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 5:
    SET_GPR_U32(ctx, 5, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 6:
    SET_GPR_U32(ctx, 6, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 7:
    SET_GPR_U32(ctx, 7, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 8:
    SET_GPR_U32(ctx, 8, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 9:
    SET_GPR_U32(ctx, 9, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 10:
    SET_GPR_U32(ctx, 10, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 11:
    SET_GPR_U32(ctx, 11, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 12:
    SET_GPR_U32(ctx, 12, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 13:
    SET_GPR_U32(ctx, 13, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 14:
    SET_GPR_U32(ctx, 14, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 15:
    SET_GPR_U32(ctx, 15, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 16:
    SET_GPR_U32(ctx, 16, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 17:
    SET_GPR_U32(ctx, 17, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 18:
    SET_GPR_U32(ctx, 18, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 19:
    SET_GPR_U32(ctx, 19, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 20:
    SET_GPR_U32(ctx, 20, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 21:
    SET_GPR_U32(ctx, 21, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 22:
    SET_GPR_U32(ctx, 22, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 23:
    SET_GPR_U32(ctx, 23, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 24:
    SET_GPR_U32(ctx, 24, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 25:
    SET_GPR_U32(ctx, 25, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 26:
    SET_GPR_U32(ctx, 26, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 27:
    SET_GPR_U32(ctx, 27, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 28:
    SET_GPR_U32(ctx, 28, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 29:
    SET_GPR_U32(ctx, 29, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 30:
    SET_GPR_U32(ctx, 30, ps2_fcr_read(26u, ctx->fcr31));
    break;
case 31:
    SET_GPR_U32(ctx, 31, ps2_fcr_read(26u, ctx->fcr31));
    break;
default:
    known = false;
}
break;
case 27:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(27u, ctx->fcr31));
    break;
case 28:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(28u, ctx->fcr31));
    break;
case 29:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(29u, ctx->fcr31));
    break;
case 30:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(30u, ctx->fcr31));
    break;
case 31:
    SET_GPR_U32(ctx, op_rt, ps2_fcr_read(31u, ctx->fcr31));
    break;
default:
    known = false;
}
break;
case 6:
switch (op_rd)
{
case 0:
    
    break;
case 1:
    
    break;
case 2:
    
    break;
case 3:
    
    break;
case 4:
    
    break;
case 5:
    
    break;
case 6:
    
    break;
case 7:
    
    break;
case 8:
    
    break;
case 9:
    
    break;
case 10:
    
    break;
case 11:
    
    break;
case 12:
    
    break;
case 13:
    
    break;
case 14:
    
    break;
case 15:
    
    break;
case 16:
    
    break;
case 17:
    
    break;
case 18:
    
    break;
case 19:
    
    break;
case 20:
    
    break;
case 21:
    
    break;
case 22:
    
    break;
case 23:
    
    break;
case 24:
    
    break;
case 25:
    
    break;
case 26:
    
    break;
case 27:
    
    break;
case 28:
    
    break;
case 29:
    
    break;
case 30:
    
    break;
case 31:
    ctx->fcr31 = GPR_U32(ctx, op_rt) & PS2_FCR31_WRITABLE;
    break;
default:
    known = false;
}
break;
case 16:
switch (raw & 63u)
{
case 0:
    ctx->f[op_sa] = FPU_ADD_S(ctx->f[op_rd], ctx->f[op_rt]);
    break;
case 1:
    ctx->f[op_sa] = FPU_SUB_S(ctx->f[op_rd], ctx->f[op_rt]);
    break;
case 2:
    ctx->f[op_sa] = FPU_MUL_S(ctx->f[op_rd], ctx->f[op_rt]);
    break;
case 3:
    { ps2_fdiv_flags(ctx->fcr31, ctx->f[op_rd], ctx->f[op_rt]); ctx->f[op_sa] = FPU_DIV_S(ctx->f[op_rd], ctx->f[op_rt]); }
    break;
case 4:
    { ps2_fsqrt_flags(ctx->fcr31, ctx->f[op_rt]); ctx->f[op_sa] = FPU_SQRT_S(ctx->f[op_rt]); }
    break;
case 5:
    ctx->f[op_sa] = FPU_ABS_S(ctx->f[op_rd]);
    break;
case 6:
    ctx->f[op_sa] = FPU_MOV_S(ctx->f[op_rd]);
    break;
case 7:
    ctx->f[op_sa] = FPU_NEG_S(ctx->f[op_rd]);
    break;
case 13:
    { int32_t tmp = FPU_CVT_W_S(ctx->f[op_rd]); std::memcpy(&ctx->f[op_sa], &tmp, sizeof(tmp)); }
    break;
case 22:
    { ps2_frsqrt_flags(ctx->fcr31, ctx->f[op_rd], ctx->f[op_rt]); ctx->f[op_sa] = FPU_RSQRT_S(ctx->f[op_rd], ctx->f[op_rt]); }
    break;
case 24:
    FPU_SET_ACC(ctx, FPU_ADD_S(ctx->f[op_rd], ctx->f[op_rt]));
    break;
case 25:
    FPU_SET_ACC(ctx, FPU_SUB_S(ctx->f[op_rd], ctx->f[op_rt]));
    break;
case 26:
    FPU_SET_ACC(ctx, FPU_MUL_S(ctx->f[op_rd], ctx->f[op_rt]));
    break;
case 28:
    ctx->f[op_sa] = FPU_MADD_S(ctx->f_acc, ctx->f[op_rd], ctx->f[op_rt]);
    break;
case 29:
    ctx->f[op_sa] = FPU_MSUB_S(ctx->f_acc, ctx->f[op_rd], ctx->f[op_rt]);
    break;
case 30:
    FPU_SET_ACC(ctx, FPU_MADD_S(ctx->f_acc, ctx->f[op_rd], ctx->f[op_rt]));
    break;
case 31:
    FPU_SET_ACC(ctx, FPU_MSUB_S(ctx->f_acc, ctx->f[op_rd], ctx->f[op_rt]));
    break;
case 36:
    { int32_t tmp = FPU_CVT_W_S(ctx->f[op_rd]); std::memcpy(&ctx->f[op_sa], &tmp, sizeof(tmp)); }
    break;
case 40:
    ctx->f[op_sa] = ps2_fmax(ctx->f[op_rd], ctx->f[op_rt]);
    break;
case 41:
    ctx->f[op_sa] = ps2_fmin(ctx->f[op_rd], ctx->f[op_rt]);
    break;
case 48:
    ctx->fcr31 &= ~0x800000;
    break;
case 50:
    ctx->fcr31 = (FPU_C_EQ_S(ctx->f[op_rd], ctx->f[op_rt])) ? (ctx->fcr31 | 0x800000) : (ctx->fcr31 & ~0x800000);
    break;
case 52:
    ctx->fcr31 = (FPU_C_LT_S(ctx->f[op_rd], ctx->f[op_rt])) ? (ctx->fcr31 | 0x800000) : (ctx->fcr31 & ~0x800000);
    break;
case 54:
    ctx->fcr31 = (FPU_C_LE_S(ctx->f[op_rd], ctx->f[op_rt])) ? (ctx->fcr31 | 0x800000) : (ctx->fcr31 & ~0x800000);
    break;
case 60:
    ctx->fcr31 = (FPU_C_LT_S(ctx->f[op_rd], ctx->f[op_rt])) ? (ctx->fcr31 | 0x800000) : (ctx->fcr31 & ~0x800000);
    break;
case 62:
    ctx->fcr31 = (FPU_C_LE_S(ctx->f[op_rd], ctx->f[op_rt])) ? (ctx->fcr31 | 0x800000) : (ctx->fcr31 & ~0x800000);
    break;
default:
    known = false;
}
break;
case 20:
switch (raw & 63u)
{
case 32:
    { int32_t tmp; std::memcpy(&tmp, &ctx->f[op_rd], sizeof(tmp)); ctx->f[op_sa] = FPU_CVT_S_W(tmp); }
    break;
default:
    known = false;
}
break;
default:
    known = false;
}
break;
case 18:
switch (op_rs)
{
case 1:
    SET_GPR_VEC(ctx, op_rt, _mm_castps_si128(ctx->vu0_vf[op_rd]));
    break;
case 2:
    SET_GPR_U32(ctx, op_rt, ps2_cfc2(ctx, op_rd));
    break;
case 5:
    ctx->vu0_vf[op_rd] = _mm_castsi128_ps(GPR_VEC(ctx, op_rt));
    break;
case 6:
    ps2_ctc2(ctx, runtime, op_rd, GPR_U32(ctx, op_rt));
    break;
default:
if (op_rs < 16u)
{
    known = false;
    break;
}
if ((raw & 60u) != 60u)
switch (raw & 63u)
{
case 0:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 1:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 2:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 3:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 4:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 5:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 6:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 7:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 8:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 9:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 10:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 11:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 12:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 13:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 14:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 15:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 16:
    { __m128 res = ps2_vmax(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 17:
    { __m128 res = ps2_vmax(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 18:
    { __m128 res = ps2_vmax(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 19:
    { __m128 res = ps2_vmax(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 20:
    { __m128 res = ps2_vmini(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 21:
    { __m128 res = ps2_vmini(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 22:
    { __m128 res = ps2_vmini(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 23:
    { __m128 res = ps2_vmini(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 24:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 25:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 26:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 27:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 28:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_q)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 29:
    { __m128 res = ps2_vmax(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 30:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 31:
    { __m128 res = ps2_vmini(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 32:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_q)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 33:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_q)); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 34:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 35:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 36:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_q)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 37:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_q)); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 38:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 39:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 40:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = PS2_VBLEND(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 41:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 42:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = PS2_VBLEND(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 43:
    { __m128 res = ps2_vmax(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 44:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = PS2_VBLEND(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 45:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 46:
    { __m128 fs_yzx = _mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(3,0,2,1)); __m128 ft_zxy = _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,1,0,2)); __m128 mul_res = PS2_VMUL(fs_yzx, ft_zxy); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 47:
    { __m128 res = ps2_vmini(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_sa] = _mm_blendv_ps(ctx->vu0_vf[op_sa], res, _mm_castsi128_ps(mask)); }
    break;
case 48:
    ctx->vi[op_sa & 15u] = ctx->vi[op_rd & 15u] + ctx->vi[op_rt & 15u];
    break;
case 49:
    ctx->vi[op_sa & 15u] = ctx->vi[op_rd & 15u] - ctx->vi[op_rt & 15u];
    break;
case 50:
switch (op_sa)
{
case 0:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 0;
    break;
case 1:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 1;
    break;
case 2:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 2;
    break;
case 3:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 3;
    break;
case 4:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 4;
    break;
case 5:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 5;
    break;
case 6:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 6;
    break;
case 7:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 7;
    break;
case 8:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 8;
    break;
case 9:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 9;
    break;
case 10:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 10;
    break;
case 11:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 11;
    break;
case 12:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 12;
    break;
case 13:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 13;
    break;
case 14:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 14;
    break;
case 15:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + 15;
    break;
case 16:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -16;
    break;
case 17:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -15;
    break;
case 18:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -14;
    break;
case 19:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -13;
    break;
case 20:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -12;
    break;
case 21:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -11;
    break;
case 22:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -10;
    break;
case 23:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -9;
    break;
case 24:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -8;
    break;
case 25:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -7;
    break;
case 26:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -6;
    break;
case 27:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -5;
    break;
case 28:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -4;
    break;
case 29:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -3;
    break;
case 30:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -2;
    break;
case 31:
    ctx->vi[op_rt & 15u] = ctx->vi[op_rd & 15u] + -1;
    break;
default:
    known = false;
}
break;
case 52:
    ctx->vi[op_sa & 15u] = ctx->vi[op_rd & 15u] & ctx->vi[op_rt & 15u];
    break;
case 53:
    ctx->vi[op_sa & 15u] = ctx->vi[op_rd & 15u] | ctx->vi[op_rt & 15u];
    break;
case 57:
    {     uint16_t instr_index = static_cast<uint16_t>(ctx->vu0_cmsar0 & 0x1FF);     uint32_t target_byte_addr = (uint32_t)instr_index << 3;     ctx->vu0_pc = target_byte_addr;     runtime->vu0StartMicroProgram(rdram, ctx, target_byte_addr); }
    break;
default:
    known = false;
}
else
switch ((op_sa << 2) | (raw & 3u))
{
case 0:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 1:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 2:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 3:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 4:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 5:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 6:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 7:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 8:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 9:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 10:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 11:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 12:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 13:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 14:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 15:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 16:
    { __m128i src = _mm_castps_si128(ctx->vu0_vf[op_rd]); __m128 res = _mm_cvtepi32_ps(src); res = _mm_mul_ps(res, _mm_set1_ps(1.0f)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_rt] = _mm_blendv_ps(ctx->vu0_vf[op_rt], res, _mm_castsi128_ps(mask)); }
    break;
case 17:
    { __m128i src = _mm_castps_si128(ctx->vu0_vf[op_rd]); __m128 res = _mm_cvtepi32_ps(src); res = _mm_mul_ps(res, _mm_set1_ps(0.0625f)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_rt] = _mm_blendv_ps(ctx->vu0_vf[op_rt], res, _mm_castsi128_ps(mask)); }
    break;
case 18:
    { __m128i src = _mm_castps_si128(ctx->vu0_vf[op_rd]); __m128 res = _mm_cvtepi32_ps(src); res = _mm_mul_ps(res, _mm_set1_ps(0.000244140625f)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_rt] = _mm_blendv_ps(ctx->vu0_vf[op_rt], res, _mm_castsi128_ps(mask)); }
    break;
case 19:
    { __m128i src = _mm_castps_si128(ctx->vu0_vf[op_rd]); __m128 res = _mm_cvtepi32_ps(src); res = _mm_mul_ps(res, _mm_set1_ps(3.05175781e-05f)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_rt] = _mm_blendv_ps(ctx->vu0_vf[op_rt], res, _mm_castsi128_ps(mask)); }
    break;
case 20:
    ps2_vu_write(ctx, op_rt, op_mask, ps2_vftoi(ctx->vu0_vf[op_rd], 1.0f));
    break;
case 21:
    ps2_vu_write(ctx, op_rt, op_mask, ps2_vftoi(ctx->vu0_vf[op_rd], 16.0f));
    break;
case 22:
    ps2_vu_write(ctx, op_rt, op_mask, ps2_vftoi(ctx->vu0_vf[op_rd], 4096.0f));
    break;
case 23:
    ps2_vu_write(ctx, op_rt, op_mask, ps2_vftoi(ctx->vu0_vf[op_rd], 32768.0f));
    break;
case 24:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(0,0,0,0))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 25:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(1,1,1,1))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 26:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(2,2,2,2))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 27:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,3,3,3))); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 28:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_q)); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 29:
    { __m128 res = _mm_and_ps(ctx->vu0_vf[op_rd], _mm_castsi128_ps(_mm_set1_epi32(0x7FFFFFFF))); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_rt] = _mm_blendv_ps(ctx->vu0_vf[op_rt], res, _mm_castsi128_ps(mask)); }
    break;
case 30:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 31:
    ps2_vclip(ctx, op_rd, op_rt);
    break;
case 32:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_q)); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 33:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_q)); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 34:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 35:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 36:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_q)); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 37:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_q)); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 38:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 39:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], _mm_set1_ps(ctx->vu0_i)); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 40:
    { __m128 res = PS2_VADD(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 41:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); __m128 res = PS2_VADD(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 42:
    { __m128 res = PS2_VMUL(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 44:
    { __m128 res = PS2_VSUB(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 45:
    { __m128 mul_res = PS2_VMUL(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rt]); __m128 res = PS2_VSUB(ctx->vu0_acc, mul_res); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 46:
    { __m128 fs_yzx = _mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(3,0,2,1)); __m128 ft_zxy = _mm_shuffle_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rt], _MM_SHUFFLE(3,1,0,2)); __m128 res = PS2_VMUL(fs_yzx, ft_zxy); ctx->vu0_acc = _mm_blendv_ps(ctx->vu0_acc, res, _mm_castsi128_ps(kLanes[op_mask])); ps2_vu_flags(ctx, op_mask, res); }
    break;
case 47:
    
    break;
case 48:
    { __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_rt] = _mm_blendv_ps(ctx->vu0_vf[op_rt], ctx->vu0_vf[op_rd], _mm_castsi128_ps(mask)); }
    break;
case 49:
    { __m128 res = _mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,3,2,1)); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_rt] = _mm_blendv_ps(ctx->vu0_vf[op_rt], res, _mm_castsi128_ps(mask)); }
    break;
case 52:
    ps2_vlq(ctx, runtime->memory().getVU0Data(), op_rt, op_mask, ctx->vi[op_rd & 15u]); ctx->vi[op_rd & 15u] = static_cast<uint16_t>(ctx->vi[op_rd & 15u] + 1);
    break;
case 53:
    ps2_vsq(ctx, runtime->memory().getVU0Data(), op_rd, op_mask, ctx->vi[op_rt & 15u]); ctx->vi[op_rt & 15u] = static_cast<uint16_t>(ctx->vi[op_rt & 15u] + 1);
    break;
case 54:
    ctx->vi[op_rd & 15u] = static_cast<uint16_t>(ctx->vi[op_rd & 15u] - 1); ps2_vlq(ctx, runtime->memory().getVU0Data(), op_rt, op_mask, ctx->vi[op_rd & 15u]);
    break;
case 55:
    ctx->vi[op_rt & 15u] = static_cast<uint16_t>(ctx->vi[op_rt & 15u] - 1); ps2_vsq(ctx, runtime->memory().getVU0Data(), op_rd, op_mask, ctx->vi[op_rt & 15u]);
    break;
case 56:
switch (op_mask)
{
case 0:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 0), ps2_vu_field(ctx, op_rt, 0));
    break;
case 1:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 1), ps2_vu_field(ctx, op_rt, 0));
    break;
case 2:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 2), ps2_vu_field(ctx, op_rt, 0));
    break;
case 3:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 3), ps2_vu_field(ctx, op_rt, 0));
    break;
case 4:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 0), ps2_vu_field(ctx, op_rt, 1));
    break;
case 5:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 1), ps2_vu_field(ctx, op_rt, 1));
    break;
case 6:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 2), ps2_vu_field(ctx, op_rt, 1));
    break;
case 7:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 3), ps2_vu_field(ctx, op_rt, 1));
    break;
case 8:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 0), ps2_vu_field(ctx, op_rt, 2));
    break;
case 9:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 1), ps2_vu_field(ctx, op_rt, 2));
    break;
case 10:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 2), ps2_vu_field(ctx, op_rt, 2));
    break;
case 11:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 3), ps2_vu_field(ctx, op_rt, 2));
    break;
case 12:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 0), ps2_vu_field(ctx, op_rt, 3));
    break;
case 13:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 1), ps2_vu_field(ctx, op_rt, 3));
    break;
case 14:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 2), ps2_vu_field(ctx, op_rt, 3));
    break;
case 15:
    ps2_vdiv(ctx, ps2_vu_field(ctx, op_rd, 3), ps2_vu_field(ctx, op_rt, 3));
    break;
default:
    known = false;
}
break;
case 57:
switch (op_mask)
{
case 0:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 0));
    break;
case 1:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 0));
    break;
case 2:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 0));
    break;
case 3:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 0));
    break;
case 4:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 1));
    break;
case 5:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 1));
    break;
case 6:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 1));
    break;
case 7:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 1));
    break;
case 8:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 2));
    break;
case 9:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 2));
    break;
case 10:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 2));
    break;
case 11:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 2));
    break;
case 12:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 3));
    break;
case 13:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 3));
    break;
case 14:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 3));
    break;
case 15:
    ps2_vsqrt(ctx, ps2_vu_field(ctx, op_rt, 3));
    break;
default:
    known = false;
}
break;
case 58:
switch (op_mask)
{
case 0:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 0), ps2_vu_field(ctx, op_rt, 0));
    break;
case 1:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 1), ps2_vu_field(ctx, op_rt, 0));
    break;
case 2:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 2), ps2_vu_field(ctx, op_rt, 0));
    break;
case 3:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 3), ps2_vu_field(ctx, op_rt, 0));
    break;
case 4:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 0), ps2_vu_field(ctx, op_rt, 1));
    break;
case 5:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 1), ps2_vu_field(ctx, op_rt, 1));
    break;
case 6:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 2), ps2_vu_field(ctx, op_rt, 1));
    break;
case 7:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 3), ps2_vu_field(ctx, op_rt, 1));
    break;
case 8:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 0), ps2_vu_field(ctx, op_rt, 2));
    break;
case 9:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 1), ps2_vu_field(ctx, op_rt, 2));
    break;
case 10:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 2), ps2_vu_field(ctx, op_rt, 2));
    break;
case 11:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 3), ps2_vu_field(ctx, op_rt, 2));
    break;
case 12:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 0), ps2_vu_field(ctx, op_rt, 3));
    break;
case 13:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 1), ps2_vu_field(ctx, op_rt, 3));
    break;
case 14:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 2), ps2_vu_field(ctx, op_rt, 3));
    break;
case 15:
    ps2_vrsqrt(ctx, ps2_vu_field(ctx, op_rd, 3), ps2_vu_field(ctx, op_rt, 3));
    break;
default:
    known = false;
}
break;
case 59:
    
    break;
case 60:
switch (op_mask)
{
case 0:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,0))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 1:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,1))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 2:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,2))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 3:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,3))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 4:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,0))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 5:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,1))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 6:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,2))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 7:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,3))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 8:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,0))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 9:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,1))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 10:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,2))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 11:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,3))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 12:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,0))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 13:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,1))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 14:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,2))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
case 15:
    { uint32_t bits; float src = _mm_cvtss_f32(_mm_shuffle_ps(ctx->vu0_vf[op_rd], ctx->vu0_vf[op_rd], _MM_SHUFFLE(0,0,0,3))); std::memcpy(&bits, &src, sizeof(bits)); ctx->vi[op_rt & 15u] = (uint16_t)(bits & 0xFFFF); }
    break;
default:
    known = false;
}
break;
case 61:
    { uint32_t tmp = (uint32_t)(int32_t)(int16_t)ctx->vi[op_rd & 15u]; float val; std::memcpy(&val, &tmp, sizeof(val)); __m128 res = _mm_set1_ps(val); __m128i mask = kLanes[op_mask]; ctx->vu0_vf[op_rt] = _mm_blendv_ps(ctx->vu0_vf[op_rt], res, _mm_castsi128_ps(mask)); }
    break;
case 62:
    ps2_vilw(ctx, runtime->memory().getVU0Data(), op_rt, op_mask, ctx->vi[op_rd & 15u]);
    break;
case 63:
    ps2_visw(ctx, runtime->memory().getVU0Data(), op_rt, op_mask, ctx->vi[op_rd & 15u]);
    break;
case 64:
    ps2_vrnext(ctx, op_rt, op_mask);
    break;
case 65:
    ps2_vu_write(ctx, op_rt, op_mask, ctx->vu0_r);
    break;
case 66:
switch (op_mask)
{
case 0:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 0));
    break;
case 1:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 1));
    break;
case 2:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 2));
    break;
case 3:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 3));
    break;
case 4:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 0));
    break;
case 5:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 1));
    break;
case 6:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 2));
    break;
case 7:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 3));
    break;
case 8:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 0));
    break;
case 9:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 1));
    break;
case 10:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 2));
    break;
case 11:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 3));
    break;
case 12:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 0));
    break;
case 13:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 1));
    break;
case 14:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 2));
    break;
case 15:
    ps2_vrinit(ctx, ps2_vu_field(ctx, op_rd, 3));
    break;
default:
    known = false;
}
break;
case 67:
switch (op_mask)
{
case 0:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 0));
    break;
case 1:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 1));
    break;
case 2:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 2));
    break;
case 3:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 3));
    break;
case 4:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 0));
    break;
case 5:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 1));
    break;
case 6:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 2));
    break;
case 7:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 3));
    break;
case 8:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 0));
    break;
case 9:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 1));
    break;
case 10:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 2));
    break;
case 11:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 3));
    break;
case 12:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 0));
    break;
case 13:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 1));
    break;
case 14:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 2));
    break;
case 15:
    ps2_vrxor(ctx, ps2_vu_field(ctx, op_rd, 3));
    break;
default:
    known = false;
}
break;
default:
    known = false;
}
}
break;
case 24:
    { int64_t src = (int64_t)GPR_S64(ctx, op_rs); int64_t imm = (int64_t)(int32_t)op_simm; int64_t res = src + imm; if (((src ^ imm) >= 0) && ((src ^ res) < 0))     runtime->SignalException(ctx, EXCEPTION_INTEGER_OVERFLOW); else SET_GPR_S64(ctx, op_rt, res); }
    break;
case 25:
    SET_GPR_S64(ctx, op_rt, (int64_t)GPR_S64(ctx, op_rs) + (int64_t)(int32_t)op_simm);
    break;
case 26:
    { uint32_t addr = ADD32(GPR_U32(ctx, op_rs), op_simm); uint32_t aligned_addr = addr & ~7u; uint32_t offset = addr & 7u; uint64_t mem = READ64(aligned_addr); uint32_t shift = (7u - offset) << 3; uint64_t keepMask = (shift == 0) ? 0ull : ((1ull << shift) - 1ull); SET_GPR_U64(ctx, op_rt, (GPR_U64(ctx, op_rt) & keepMask) | (mem << shift)); }
    break;
case 27:
    { uint32_t addr = ADD32(GPR_U32(ctx, op_rs), op_simm); uint32_t aligned_addr = addr & ~7u; uint32_t offset = addr & 7u; uint64_t mem = READ64(aligned_addr); uint32_t shift = offset << 3; uint64_t keepMask = (offset == 0) ? 0ull : (0xFFFFFFFFFFFFFFFFull << ((8u - offset) << 3)); SET_GPR_U64(ctx, op_rt, (GPR_U64(ctx, op_rt) & keepMask) | (mem >> shift)); }
    break;
case 28:
switch (raw & 63u)
{
case 0:
    { uint64_t acc = Ps2HiLoToU64(ctx->hi, ctx->lo); int64_t prod = (int64_t)GPR_S32(ctx, op_rs) * (int64_t)GPR_S32(ctx, op_rt); int64_t result = acc + prod; ctx->lo = Ps2SignExt32ToU64((uint32_t)result); ctx->hi = Ps2SignExt32ToU64((uint32_t)(result >> 32)); SET_GPR_S32(ctx, op_rd, (int32_t)result); }
    break;
case 1:
    { uint64_t acc = Ps2HiLoToU64(ctx->hi, ctx->lo); uint64_t prod = (uint64_t)GPR_U32(ctx, op_rs) * (uint64_t)GPR_U32(ctx, op_rt); uint64_t result = acc + prod; ctx->lo = Ps2SignExt32ToU64((uint32_t)result); ctx->hi = Ps2SignExt32ToU64((uint32_t)(result >> 32)); SET_GPR_S32(ctx, op_rd, (int32_t)result); }
    break;
case 2:
    { uint64_t acc = Ps2HiLoToU64(ctx->hi, ctx->lo); int64_t prod = (int64_t)GPR_S32(ctx, op_rs) * (int64_t)GPR_S32(ctx, op_rt); int64_t result = acc - prod; ctx->lo = Ps2SignExt32ToU64((uint32_t)result); ctx->hi = Ps2SignExt32ToU64((uint32_t)(result >> 32)); SET_GPR_S32(ctx, op_rd, (int32_t)result); }
    break;
case 3:
    { uint64_t acc = Ps2HiLoToU64(ctx->hi, ctx->lo); uint64_t prod = (uint64_t)GPR_U32(ctx, op_rs) * (uint64_t)GPR_U32(ctx, op_rt); uint64_t result = acc - prod; ctx->lo = Ps2SignExt32ToU64((uint32_t)result); ctx->hi = Ps2SignExt32ToU64((uint32_t)(result >> 32)); SET_GPR_S32(ctx, op_rd, (int32_t)result); }
    break;
case 4:
    { uint64_t v = GPR_U64(ctx, op_rs); uint32_t lo = (uint32_t)(v & 0xFFFFFFFFu); uint32_t hi = (uint32_t)(v >> 32); uint64_t out = ((uint64_t)ps2_plzcw32(hi) << 32) | (uint64_t)ps2_plzcw32(lo); SET_GPR_U64(ctx, op_rd, out); }
    break;
case 8:
switch (op_sa)
{
case 0:
    SET_GPR_VEC(ctx, op_rd, PS2_PADDW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 1:
    SET_GPR_VEC(ctx, op_rd, PS2_PSUBW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 2:
    SET_GPR_VEC(ctx, op_rd, PS2_PCGTW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 3:
    SET_GPR_VEC(ctx, op_rd, PS2_PMAXW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 4:
    SET_GPR_VEC(ctx, op_rd, PS2_PADDH(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 5:
    SET_GPR_VEC(ctx, op_rd, PS2_PSUBH(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 6:
    SET_GPR_VEC(ctx, op_rd, PS2_PCGTH(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 7:
    SET_GPR_VEC(ctx, op_rd, PS2_PMAXH(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 8:
    SET_GPR_VEC(ctx, op_rd, PS2_PADDB(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 9:
    SET_GPR_VEC(ctx, op_rd, PS2_PSUBB(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 10:
    SET_GPR_VEC(ctx, op_rd, PS2_PCGTB(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 16:
    SET_GPR_VEC(ctx, op_rd, PS2_PADDSW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 17:
    SET_GPR_VEC(ctx, op_rd, PS2_PSUBSW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 18:
    SET_GPR_VEC(ctx, op_rd, PS2_PEXTLW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 19:
    SET_GPR_VEC(ctx, op_rd, PS2_PPACW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 20:
    SET_GPR_VEC(ctx, op_rd, _mm_adds_epi16(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 21:
    SET_GPR_VEC(ctx, op_rd, _mm_subs_epi16(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 22:
    SET_GPR_VEC(ctx, op_rd, PS2_PEXTLH(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 23:
    SET_GPR_VEC(ctx, op_rd, PS2_PPACH(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 24:
    SET_GPR_VEC(ctx, op_rd, _mm_adds_epi8(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 25:
    SET_GPR_VEC(ctx, op_rd, _mm_subs_epi8(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 26:
    SET_GPR_VEC(ctx, op_rd, PS2_PEXTLB(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 27:
    SET_GPR_VEC(ctx, op_rd, PS2_PPACB(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 30:
    { __m128i rt = GPR_VEC(ctx, op_rt); 
   __m128i m1 = _mm_set1_epi32(0x0000001F); 
   __m128i m2 = _mm_set1_epi32(0x000003E0); 
   __m128i m3 = _mm_set1_epi32(0x00007C00); 
   __m128i m4 = _mm_set1_epi32(0x00008000); 
   __m128i a1 = _mm_slli_epi32(_mm_and_si128(rt, m1), 3); 
   __m128i a2 = _mm_slli_epi32(_mm_and_si128(rt, m2), 6); 
   __m128i a3 = _mm_slli_epi32(_mm_and_si128(rt, m3), 9); 
   __m128i a4 = _mm_slli_epi32(_mm_and_si128(rt, m4), 16); 
   SET_GPR_VEC(ctx, op_rd, _mm_or_si128(_mm_or_si128(a1, a2), _mm_or_si128(a3, a4))); }
    break;
case 31:
    { __m128i rt = GPR_VEC(ctx, op_rt); 
   __m128i m1 = _mm_set1_epi32(0x0000001F); 
   __m128i m2 = _mm_set1_epi32(0x000003E0); 
   __m128i m3 = _mm_set1_epi32(0x00007C00); 
   __m128i m4 = _mm_set1_epi32(0x00008000); 
   __m128i a1 = _mm_and_si128(_mm_srli_epi32(rt, 3), m1); 
   __m128i a2 = _mm_and_si128(_mm_srli_epi32(rt, 6), m2); 
   __m128i a3 = _mm_and_si128(_mm_srli_epi32(rt, 9), m3); 
   __m128i a4 = _mm_and_si128(_mm_srli_epi32(rt, 16), m4); 
   SET_GPR_VEC(ctx, op_rd, _mm_or_si128(_mm_or_si128(a1, a2), _mm_or_si128(a3, a4))); }
    break;
default:
    known = false;
}
break;
case 9:
switch (op_sa)
{
case 0:
    ps2_pmulw<true, Ps2WordMul::Add>(ctx, op_rd, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 2:
    SET_GPR_VEC(ctx, op_rd, PS2_PSLLVW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 3:
    SET_GPR_VEC(ctx, op_rd, PS2_PSRLVW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 4:
    ps2_pmulw<true, Ps2WordMul::Sub>(ctx, op_rd, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 8:
    SET_GPR_VEC(ctx, op_rd, ps2_get_hi(ctx));
    break;
case 9:
    SET_GPR_VEC(ctx, op_rd, ps2_get_lo(ctx));
    break;
case 10:
    SET_GPR_VEC(ctx, op_rd, PS2_PINTH(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 12:
    ps2_pmulw<true, Ps2WordMul::Set>(ctx, op_rd, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 13:
    ps2_pdivw(ctx, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 14:
    SET_GPR_VEC(ctx, op_rd, PS2_PCPYLD(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 16:
    ps2_pmulh<Ps2WordMul::Add>(ctx, op_rd, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 17:
    ps2_phmulh<false>(ctx, op_rd, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 18:
    SET_GPR_VEC(ctx, op_rd, PS2_PAND(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 19:
    SET_GPR_VEC(ctx, op_rd, PS2_PXOR(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 20:
    ps2_pmulh<Ps2WordMul::Sub>(ctx, op_rd, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 21:
    ps2_phmulh<true>(ctx, op_rd, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 26:
    SET_GPR_VEC(ctx, op_rd, PS2_PEXEH(GPR_VEC(ctx, op_rt)));
    break;
case 27:
    SET_GPR_VEC(ctx, op_rd, PS2_PREVH(GPR_VEC(ctx, op_rt)));
    break;
case 28:
    ps2_pmulh<Ps2WordMul::Set>(ctx, op_rd, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 29:
    ps2_pdivbw(ctx, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 30:
    SET_GPR_VEC(ctx, op_rd, PS2_PEXEW(GPR_VEC(ctx, op_rt)));
    break;
case 31:
    SET_GPR_VEC(ctx, op_rd, PS2_PROT3W(GPR_VEC(ctx, op_rt)));
    break;
default:
    known = false;
}
break;
case 16:
    SET_GPR_U64(ctx, op_rd, ctx->hi1);
    break;
case 17:
    ctx->hi1 = GPR_U64(ctx, op_rs);
    break;
case 18:
    SET_GPR_U64(ctx, op_rd, ctx->lo1);
    break;
case 19:
    ctx->lo1 = GPR_U64(ctx, op_rs);
    break;
case 24:
    { int64_t result = (int64_t)GPR_S32(ctx, op_rs) * (int64_t)GPR_S32(ctx, op_rt); ctx->lo1 = (uint64_t)(int64_t)(int32_t)result; ctx->hi1 = (uint64_t)(int64_t)(int32_t)(result >> 32); SET_GPR_S32(ctx, op_rd, (int32_t)result); }
    break;
case 25:
    { uint64_t result = (uint64_t)GPR_U32(ctx, op_rs) * (uint64_t)GPR_U32(ctx, op_rt); ctx->lo1 = (uint64_t)(int64_t)(int32_t)result; ctx->hi1 = (uint64_t)(int64_t)(int32_t)(result >> 32); SET_GPR_S32(ctx, op_rd, (int32_t)result); }
    break;
case 26:
    { int32_t divisor = GPR_S32(ctx, op_rt); int32_t dividend = GPR_S32(ctx, op_rs); if (divisor != 0) {     if (divisor == -1 && dividend == INT32_MIN) {         ctx->lo1 = (uint64_t)(int64_t)INT32_MIN; ctx->hi1 = 0;     } else {         ctx->lo1 = (uint64_t)(int64_t)(dividend / divisor);         ctx->hi1 = (uint64_t)(int64_t)(dividend % divisor);     } } else {     ctx->lo1 = (dividend < 0) ? 1ull : 0xFFFFFFFFFFFFFFFFull; ctx->hi1 = (uint64_t)(int64_t)dividend; } }
    break;
case 27:
    { uint32_t divisor = GPR_U32(ctx, op_rt); if (divisor != 0) { ctx->lo1 = (uint64_t)(int64_t)(int32_t)(GPR_U32(ctx, op_rs) / divisor); ctx->hi1 = (uint64_t)(int64_t)(int32_t)(GPR_U32(ctx, op_rs) % divisor); } else { ctx->lo1=0xFFFFFFFFFFFFFFFFull; ctx->hi1=(uint64_t)(int64_t)(int32_t)GPR_U32(ctx,op_rs); } }
    break;
case 32:
    { uint64_t acc = Ps2HiLoToU64(ctx->hi1, ctx->lo1); int64_t prod = (int64_t)GPR_S32(ctx, op_rs) * (int64_t)GPR_S32(ctx, op_rt); int64_t result = acc + prod; ctx->lo1 = Ps2SignExt32ToU64((uint32_t)result); ctx->hi1 = Ps2SignExt32ToU64((uint32_t)(result >> 32)); SET_GPR_S32(ctx, op_rd, (int32_t)result); }
    break;
case 33:
    { uint64_t acc = Ps2HiLoToU64(ctx->hi1, ctx->lo1); uint64_t prod = (uint64_t)GPR_U32(ctx, op_rs) * (uint64_t)GPR_U32(ctx, op_rt); uint64_t result = acc + prod; ctx->lo1 = Ps2SignExt32ToU64((uint32_t)result); ctx->hi1 = Ps2SignExt32ToU64((uint32_t)(result >> 32)); SET_GPR_S32(ctx, op_rd, (int32_t)result); }
    break;
case 40:
switch (op_sa)
{
case 1:
    SET_GPR_VEC(ctx, op_rd, PS2_PABSW(GPR_VEC(ctx, op_rt)));
    break;
case 2:
    SET_GPR_VEC(ctx, op_rd, PS2_PCEQW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 3:
    SET_GPR_VEC(ctx, op_rd, PS2_PMINW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 4:
    { __m128i rs = GPR_VEC(ctx, op_rs); __m128i rt = GPR_VEC(ctx, op_rt); 
   __m128i sub = _mm_sub_epi16(rs, rt); 
   __m128i add = _mm_add_epi16(rs, rt); 
   SET_GPR_VEC(ctx, op_rd, _mm_unpacklo_epi64(sub, _mm_unpackhi_epi64(add, add))); }
    break;
case 5:
    SET_GPR_VEC(ctx, op_rd, PS2_PABSH(GPR_VEC(ctx, op_rt)));
    break;
case 6:
    SET_GPR_VEC(ctx, op_rd, PS2_PCEQH(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 7:
    SET_GPR_VEC(ctx, op_rd, PS2_PMINH(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 10:
    SET_GPR_VEC(ctx, op_rd, PS2_PCEQB(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 16:
    SET_GPR_VEC(ctx, op_rd, ps2_paddu32(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 17:
    SET_GPR_VEC(ctx, op_rd, ps2_psubu32(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 18:
    SET_GPR_VEC(ctx, op_rd, PS2_PEXTUW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 20:
    SET_GPR_VEC(ctx, op_rd, _mm_adds_epu16(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 21:
    SET_GPR_VEC(ctx, op_rd, _mm_subs_epu16(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 22:
    SET_GPR_VEC(ctx, op_rd, PS2_PEXTUH(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 24:
    SET_GPR_VEC(ctx, op_rd, _mm_adds_epu8(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 25:
    SET_GPR_VEC(ctx, op_rd, _mm_subs_epu8(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 26:
    SET_GPR_VEC(ctx, op_rd, PS2_PEXTUB(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 27:
    SET_GPR_VEC(ctx, op_rd, PS2_QFSRV(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt), ctx->sa));
    break;
default:
    known = false;
}
break;
case 41:
switch (op_sa)
{
case 0:
    ps2_pmulw<false, Ps2WordMul::Add>(ctx, op_rd, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 3:
    SET_GPR_VEC(ctx, op_rd, PS2_PSRAVW(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 8:
    ps2_set_hi(ctx, GPR_VEC(ctx, op_rs));
    break;
case 9:
    ps2_set_lo(ctx, GPR_VEC(ctx, op_rs));
    break;
case 10:
    SET_GPR_VEC(ctx, op_rd, PS2_PINTEH(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 12:
    ps2_pmulw<false, Ps2WordMul::Set>(ctx, op_rd, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 13:
    ps2_pdivuw(ctx, GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt));
    break;
case 14:
    SET_GPR_VEC(ctx, op_rd, _mm_unpackhi_epi64(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 18:
    SET_GPR_VEC(ctx, op_rd, PS2_POR(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 19:
    SET_GPR_VEC(ctx, op_rd, PS2_PNOR(GPR_VEC(ctx, op_rs), GPR_VEC(ctx, op_rt)));
    break;
case 26:
    SET_GPR_VEC(ctx, op_rd, PS2_PEXCH(GPR_VEC(ctx, op_rt)));
    break;
case 27:
    { __m128i src = GPR_VEC(ctx, op_rt); uint16_t l = _mm_extract_epi16(src, 0); uint16_t h = _mm_extract_epi16(src, 4); 
   SET_GPR_VEC(ctx, op_rd, _mm_set_epi16(h,h,h,h, l,l,l,l)); }
    break;
case 30:
    SET_GPR_VEC(ctx, op_rd, PS2_PEXCW(GPR_VEC(ctx, op_rt)));
    break;
default:
    known = false;
}
break;
case 48:
switch (op_sa)
{
case 0:
    SET_GPR_VEC(ctx, op_rd, PS2_PMFHL_LW(ctx));
    break;
case 1:
    SET_GPR_VEC(ctx, op_rd, PS2_PMFHL_UW(ctx));
    break;
case 2:
    SET_GPR_VEC(ctx, op_rd, PS2_PMFHL_SLW(ctx));
    break;
case 3:
    SET_GPR_VEC(ctx, op_rd, PS2_PMFHL_LH(ctx));
    break;
case 4:
    SET_GPR_VEC(ctx, op_rd, PS2_PMFHL_SH(ctx));
    break;
default:
    known = false;
}
break;
case 49:
switch (op_sa)
{
case 0:
    PS2_PMTHL_LW(ctx, GPR_VEC(ctx, op_rs));
    break;
default:
    known = false;
}
break;
case 52:
switch (op_sa)
{
case 0:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 0));
    break;
case 1:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 1));
    break;
case 2:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 2));
    break;
case 3:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 3));
    break;
case 4:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 4));
    break;
case 5:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 5));
    break;
case 6:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 6));
    break;
case 7:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 7));
    break;
case 8:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 8));
    break;
case 9:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 9));
    break;
case 10:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 10));
    break;
case 11:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 11));
    break;
case 12:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 12));
    break;
case 13:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 13));
    break;
case 14:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 14));
    break;
case 15:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 15));
    break;
case 16:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 0));
    break;
case 17:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 1));
    break;
case 18:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 2));
    break;
case 19:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 3));
    break;
case 20:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 4));
    break;
case 21:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 5));
    break;
case 22:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 6));
    break;
case 23:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 7));
    break;
case 24:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 8));
    break;
case 25:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 9));
    break;
case 26:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 10));
    break;
case 27:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 11));
    break;
case 28:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 12));
    break;
case 29:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 13));
    break;
case 30:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 14));
    break;
case 31:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi16(GPR_VEC(ctx, op_rt), 15));
    break;
default:
    known = false;
}
break;
case 54:
switch (op_sa)
{
case 0:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 0));
    break;
case 1:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 1));
    break;
case 2:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 2));
    break;
case 3:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 3));
    break;
case 4:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 4));
    break;
case 5:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 5));
    break;
case 6:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 6));
    break;
case 7:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 7));
    break;
case 8:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 8));
    break;
case 9:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 9));
    break;
case 10:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 10));
    break;
case 11:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 11));
    break;
case 12:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 12));
    break;
case 13:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 13));
    break;
case 14:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 14));
    break;
case 15:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 15));
    break;
case 16:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 0));
    break;
case 17:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 1));
    break;
case 18:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 2));
    break;
case 19:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 3));
    break;
case 20:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 4));
    break;
case 21:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 5));
    break;
case 22:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 6));
    break;
case 23:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 7));
    break;
case 24:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 8));
    break;
case 25:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 9));
    break;
case 26:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 10));
    break;
case 27:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 11));
    break;
case 28:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 12));
    break;
case 29:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 13));
    break;
case 30:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 14));
    break;
case 31:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi16(GPR_VEC(ctx, op_rt), 15));
    break;
default:
    known = false;
}
break;
case 55:
switch (op_sa)
{
case 0:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 0));
    break;
case 1:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 1));
    break;
case 2:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 2));
    break;
case 3:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 3));
    break;
case 4:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 4));
    break;
case 5:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 5));
    break;
case 6:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 6));
    break;
case 7:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 7));
    break;
case 8:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 8));
    break;
case 9:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 9));
    break;
case 10:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 10));
    break;
case 11:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 11));
    break;
case 12:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 12));
    break;
case 13:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 13));
    break;
case 14:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 14));
    break;
case 15:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 15));
    break;
case 16:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 0));
    break;
case 17:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 1));
    break;
case 18:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 2));
    break;
case 19:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 3));
    break;
case 20:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 4));
    break;
case 21:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 5));
    break;
case 22:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 6));
    break;
case 23:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 7));
    break;
case 24:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 8));
    break;
case 25:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 9));
    break;
case 26:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 10));
    break;
case 27:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 11));
    break;
case 28:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 12));
    break;
case 29:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 13));
    break;
case 30:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 14));
    break;
case 31:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi16(GPR_VEC(ctx, op_rt), 15));
    break;
default:
    known = false;
}
break;
case 60:
    SET_GPR_VEC(ctx, op_rd, _mm_slli_epi32(GPR_VEC(ctx, op_rt), op_sa));
    break;
case 62:
    SET_GPR_VEC(ctx, op_rd, _mm_srli_epi32(GPR_VEC(ctx, op_rt), op_sa));
    break;
case 63:
    SET_GPR_VEC(ctx, op_rd, _mm_srai_epi32(GPR_VEC(ctx, op_rt), op_sa));
    break;
default:
    known = false;
}
break;
case 30:
    SET_GPR_VEC(ctx, op_rt, READ128(ADD32(GPR_U32(ctx, op_rs), op_simm)));
    break;
case 31:
    WRITE128(ADD32(GPR_U32(ctx, op_rs), op_simm), GPR_VEC(ctx, op_rt));
    break;
case 32:
    SET_GPR_S32(ctx, op_rt, (int8_t)READ8(ADD32(GPR_U32(ctx, op_rs), op_simm)));
    break;
case 33:
    SET_GPR_S32(ctx, op_rt, (int16_t)READ16(ADD32(GPR_U32(ctx, op_rs), op_simm)));
    break;
case 34:
    { uint32_t addr = ADD32(GPR_U32(ctx, op_rs), op_simm); uint32_t aligned_addr = addr & ~3u; uint32_t offset = addr & 3u; uint32_t mem = READ32(aligned_addr); uint32_t shift = (3u - offset) << 3; uint32_t keepMask = (shift == 0) ? 0u : ((1u << shift) - 1u); uint32_t merged = (GPR_U32(ctx, op_rt) & keepMask) | (mem << shift); SET_GPR_S32(ctx, op_rt, (int32_t)merged); }
    break;
case 35:
    SET_GPR_S32(ctx, op_rt, (int32_t)READ32(ADD32(GPR_U32(ctx, op_rs), op_simm)));
    break;
case 36:
    SET_GPR_ZE32(ctx, op_rt, (uint8_t)READ8(ADD32(GPR_U32(ctx, op_rs), op_simm)));
    break;
case 37:
    SET_GPR_ZE32(ctx, op_rt, (uint16_t)READ16(ADD32(GPR_U32(ctx, op_rs), op_simm)));
    break;
case 38:
    { uint32_t addr = ADD32(GPR_U32(ctx, op_rs), op_simm); uint32_t aligned_addr = addr & ~3u; uint32_t offset = addr & 3u; uint32_t mem = READ32(aligned_addr); uint32_t shift = offset << 3; uint32_t keepMask = (offset == 0) ? 0u : (0xFFFFFFFFu << ((4u - offset) << 3)); uint32_t merged32 = (GPR_U32(ctx, op_rt) & keepMask) | (mem >> shift); uint64_t merged64 = (GPR_U64(ctx, op_rt) & 0xFFFFFFFF00000000ull) | (uint64_t)merged32; if (offset == 0) merged64 = (uint64_t)(int64_t)(int32_t)merged32; SET_GPR_U64(ctx, op_rt, merged64); }
    break;
case 39:
    SET_GPR_ZE32(ctx, op_rt, READ32(ADD32(GPR_U32(ctx, op_rs), op_simm)));
    break;
case 40:
    WRITE8(ADD32(GPR_U32(ctx, op_rs), op_simm), (uint8_t)GPR_U32(ctx, op_rt));
    break;
case 41:
    WRITE16(ADD32(GPR_U32(ctx, op_rs), op_simm), (uint16_t)GPR_U32(ctx, op_rt));
    break;
case 42:
    { uint32_t addr = ADD32(GPR_U32(ctx, op_rs), op_simm); uint32_t aligned_addr = addr & ~3u; uint32_t offset = addr & 3u; uint32_t shift = (3u - offset) << 3; uint32_t mask = 0xFFFFFFFFu >> shift; uint32_t old_data = READ32(aligned_addr); uint32_t val = GPR_U32(ctx, op_rt); uint32_t new_data = (old_data & ~mask) | ((val >> shift) & mask); WRITE32(aligned_addr, new_data); }
    break;
case 43:
    WRITE32(ADD32(GPR_U32(ctx, op_rs), op_simm), GPR_U32(ctx, op_rt));
    break;
case 44:
    { uint32_t addr = ADD32(GPR_U32(ctx, op_rs), op_simm); uint32_t aligned_addr = addr & ~7u; uint32_t offset = addr & 7u; uint32_t shift = (7u - offset) << 3; uint64_t mask = 0xFFFFFFFFFFFFFFFFull >> shift; uint64_t old_data = READ64(aligned_addr); uint64_t val = GPR_U64(ctx, op_rt); uint64_t new_data = (old_data & ~mask) | ((val >> shift) & mask); WRITE64(aligned_addr, new_data); }
    break;
case 45:
    { uint32_t addr = ADD32(GPR_U32(ctx, op_rs), op_simm); uint32_t aligned_addr = addr & ~7u; uint32_t offset = addr & 7u; uint32_t shift = offset << 3; uint64_t mask = 0xFFFFFFFFFFFFFFFFull << shift; uint64_t old_data = READ64(aligned_addr); uint64_t val = GPR_U64(ctx, op_rt); uint64_t new_data = (old_data & ~mask) | ((val << shift) & mask); WRITE64(aligned_addr, new_data); }
    break;
case 46:
    { uint32_t addr = ADD32(GPR_U32(ctx, op_rs), op_simm); uint32_t aligned_addr = addr & ~3u; uint32_t offset = addr & 3u; uint32_t shift = offset << 3; uint32_t mask = 0xFFFFFFFFu << shift; uint32_t old_data = READ32(aligned_addr); uint32_t val = GPR_U32(ctx, op_rt); uint32_t new_data = (old_data & ~mask) | ((val << shift) & mask); WRITE32(aligned_addr, new_data); }
    break;
case 47:
    
    break;
case 48:
    { uint32_t addr = ADD32(GPR_U32(ctx, op_rs), op_simm); SET_GPR_S32(ctx, op_rt, (int32_t)READ32(addr)); ctx->llbit = 1; ctx->lladdr = addr; }
    break;
case 49:
    { uint32_t bits = READ32(ADD32(GPR_U32(ctx, op_rs), op_simm)); float f; std::memcpy(&f, &bits, sizeof(f)); ctx->f[op_rt] = f; }
    break;
case 51:
    
    break;
case 54:
    ctx->vu0_vf[op_rt] = _mm_castsi128_ps(READ128(ADD32(GPR_U32(ctx, op_rs), op_simm)));
    break;
case 55:
    SET_GPR_U64(ctx, op_rt, READ64(ADD32(GPR_U32(ctx, op_rs), op_simm)));
    break;
case 56:
    { uint32_t addr = ADD32(GPR_U32(ctx, op_rs), op_simm); if (ctx->llbit && ctx->lladdr == addr) { WRITE32(addr, GPR_U32(ctx, op_rt)); SET_GPR_S32(ctx, op_rt, 1); } else { SET_GPR_S32(ctx, op_rt, 0); } ctx->llbit = 0; ctx->lladdr = 0; }
    break;
case 57:
    { float f = ctx->f[op_rt]; uint32_t bits; std::memcpy(&bits, &f, sizeof(bits)); WRITE32(ADD32(GPR_U32(ctx, op_rs), op_simm), bits); }
    break;
case 62:
    WRITE128(ADD32(GPR_U32(ctx, op_rs), op_simm), _mm_castps_si128(ctx->vu0_vf[op_rt]));
    break;
case 63:
    WRITE64(ADD32(GPR_U32(ctx, op_rs), op_simm), GPR_U64(ctx, op_rt));
    break;
default:
    known = false;
}
