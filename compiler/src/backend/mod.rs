use adam_air::{BinaryOp, Instruction, Module, Operand};
use std::collections::HashMap;

pub fn emit_assembly(module: &Module) -> Result<String, String> {
    let mut assembly = String::new();
    assembly.push_str(".data\n");
    for function in &module.functions {
        for block in &function.blocks {
            for instruction in &block.instructions {
                if let Instruction::StringConst(_, value) = instruction {
                    assembly.push_str(&format!("{}:", stable_string_label(value)));
                    assembly.push_str(".ascii ");
                    assembly.push_str(&format!("\"{}\\0\"\n", value.replace('"', "\\\"")));
                }
            }
        }
    }
    assembly.push_str(".text\n");
    assembly.push_str(".p2align 2\n");
    for function in &module.functions {
        if function.name == "main" {
            assembly.push_str(".globl _main\n");
        } else {
            assembly.push_str(&format!(".globl _{}\n", function.name));
        }
        assembly.push_str(&format!("_{}:\n", function.name));
        assembly.push_str("stp x29, x30, [sp, #-16]!\n");
        assembly.push_str("mov x29, sp\n");
        assembly.push_str("sub sp, sp, #1024\n");
        let mut slots = HashMap::<u32, i32>::new();
        for (index, _parameter) in function.parameters.iter().enumerate() {
            if index >= 8 {
                return Err("functions support at most eight parameters".into());
            }
            slots.insert(index as u32, index as i32);
            assembly.push_str(&format!(
                "str x{}, [x29, #-{}]\n",
                index,
                slot(index as u32, &slots)
            ));
        }
        let mut next_slot = function.parameters.len() as i32;
        for block in &function.blocks {
            assembly.push_str(&format!("{}:\n", block_name(&function.name, &block.name)));
            for instruction in &block.instructions {
                match instruction {
                    Instruction::Alloca(id, _) => {
                        slots.entry(id.0).or_insert_with(|| {
                            let slot = next_slot;
                            next_slot += 1;
                            slot
                        });
                    }
                    Instruction::Const(id, _, _) => {
                        slots.entry(id.0).or_insert_with(|| {
                            let slot = next_slot;
                            next_slot += 1;
                            slot
                        });
                    }
                    Instruction::Load(id, _, _)
                    | Instruction::Binary(id, _, _, _, _)
                    | Instruction::Compare(id, _, _, _, _)
                    | Instruction::Unary(id, _, _, _)
                    | Instruction::Call(id, _, _, _)
                    | Instruction::ArrayAlloca(id, _, _)
                    | Instruction::ArrayLoad(id, _, _, _) => {
                        slots.entry(id.0).or_insert_with(|| {
                            let slot = next_slot;
                            next_slot += 1;
                            slot
                        });
                    }
                    _ => {}
                }
            }
            for instruction in &block.instructions {
                emit_instruction(&mut assembly, &function.name, instruction, &slots);
                if matches!(
                    instruction,
                    Instruction::Branch(_)
                        | Instruction::CondBranch(_, _, _)
                        | Instruction::Return(_, _)
                ) {
                    assembly.push_str("\n");
                }
            }
        }
        assembly.push_str("mov sp, x29\n");
        assembly.push_str("ldp x29, x30, [sp], #16\n");
        assembly.push_str("ret\n");
    }
    Ok(assembly)
}

fn block_name(function: &str, block: &str) -> String {
    format!("_{}_{}", function, block)
}

fn emit_instruction(
    assembly: &mut String,
    function: &str,
    instruction: &Instruction,
    slots: &HashMap<u32, i32>,
) {
    match instruction {
        Instruction::Const(dst, ty, value) => {
            match value {
                Operand::I64(value) => {
                    assembly.push_str(&format!("mov x8, #{}\n", value));
                    store_slot(assembly, 8, dst.0, slots);
                }
                Operand::F64(value) => assembly.push_str(&format!("ldr x8, ={value:?}\n")),
                Operand::Bool(value) => {
                    assembly.push_str(&format!("mov x8, #{}\n", if *value { 1 } else { 0 }));
                    store_slot(assembly, 8, dst.0, slots);
                }
                Operand::Value(_) => {}
                Operand::String(value) => {
                    let label = stable_string_label(&value);
                    assembly.push_str(&format!("adrp x8, {label}@PAGE\n"));
                    assembly.push_str(&format!("add x8, x8, {label}@PAGEOFF\n"));
                    store_slot(assembly, 8, dst.0, slots);
                }
            }
            let _ = ty;
        }
        Instruction::Alloca(_, _) => {}
        Instruction::StringConst(dst, value) => {
            let label = stable_string_label(&value);
            assembly.push_str(&format!("adrp x8, {label}@PAGE\n"));
            assembly.push_str(&format!("add x8, x8, {label}@PAGEOFF\n"));
            store_slot(assembly, 8, dst.0, slots);
        }
        Instruction::Load(dst, _, address) => {
            let address_slot = slot(address.0, slots);
            assembly.push_str(&format!("ldr x8, [x29, #-{}]\n", address_slot));
            store_slot(assembly, 8, dst.0, slots);
        }
        Instruction::Store(address, value) => {
            load_operand(assembly, Operand::Value(*value), slots);
            assembly.push_str(&format!("str x8, [x29, #-{}]\n", slot(address.0, slots)));
        }
        Instruction::Binary(dst, _, op, left, right) => {
            load_operand(assembly, left.clone(), slots);
            assembly.push_str("mov x9, x8\n");
            load_operand(assembly, right.clone(), slots);
            match op {
                BinaryOp::Add => assembly.push_str("add x8, x9, x8\n"),
                BinaryOp::Sub => assembly.push_str("sub x8, x9, x8\n"),
                BinaryOp::Mul => assembly.push_str("mul x8, x9, x8\n"),
                BinaryOp::Div => assembly.push_str("sdiv x8, x9, x8\n"),
                BinaryOp::And => assembly.push_str("and x8, x9, x8\n"),
                BinaryOp::Or => assembly.push_str("orr x8, x9, x8\n"),
                BinaryOp::BitAnd => assembly.push_str("and x8, x9, x8\n"),
                BinaryOp::BitOr => assembly.push_str("orr x8, x9, x8\n"),
                BinaryOp::BitXor => assembly.push_str("eor x8, x9, x8\n"),
                BinaryOp::Shl => assembly.push_str("lsl x8, x9, x8\n"),
                BinaryOp::Shr => assembly.push_str("lsr x8, x9, x8\n"),
            }
            store_slot(assembly, 8, dst.0, slots);
        }
        Instruction::Compare(dst, _, op, left, right) => {
            load_operand(assembly, left.clone(), slots);
            assembly.push_str("mov x9, x8\n");
            load_operand(assembly, right.clone(), slots);
            assembly.push_str("cmp x9, x8\n");
            match op.as_str() {
                "==" => assembly.push_str("cset x8, eq\n"),
                "!=" => assembly.push_str("cset x8, ne\n"),
                "<" => assembly.push_str("cset x8, lt\n"),
                "<=" => assembly.push_str("cset x8, le\n"),
                ">" => assembly.push_str("cset x8, gt\n"),
                ">=" => assembly.push_str("cset x8, ge\n"),
                _ => assembly.push_str("cset x8, ne\n"),
            }
            store_slot(assembly, 8, dst.0, slots);
        }
        Instruction::Unary(dst, _, op, operand) => {
            load_operand(assembly, operand.clone(), slots);
            match op.as_str() {
                "-" => assembly.push_str("neg x8, x8\n"),
                "!" => assembly.push_str("cmp x8, #0\ncset x8, ne\ncmp x8, #0\ncset x8, eq\n"),
                _ => {}
            }
            store_slot(assembly, 8, dst.0, slots);
        }
        Instruction::Call(dst, _, name, arguments) => {
            for (index, argument) in arguments.iter().enumerate() {
                if index < 8 {
                    load_operand(assembly, argument.clone(), slots);
                    assembly.push_str(&format!("mov x{}, x8\n", index));
                }
            }
            assembly.push_str(&format!("bl _{}\n", name));
            store_slot(assembly, 0, dst.0, slots);
        }
        Instruction::Branch(target) => assembly.push_str(&format!("b _{}_{}\n", function, target)),
        Instruction::CondBranch(value, yes, no) => {
            load_operand(assembly, value.clone(), slots);
            assembly.push_str("cmp x8, #0\n");
            assembly.push_str(&format!("b.ne _{}_{}\n", function, yes));
            assembly.push_str(&format!("b _{}_{}\n", function, no));
        }
        Instruction::ArrayAlloca(_, _, _) => {}
        Instruction::ArrayLoad(dst, _, array, index) => {
            load_operand(assembly, Operand::Value(*array), slots);
            load_operand(assembly, index.clone(), slots);
            assembly.push_str("lsl x8, x8, #3\n");
            assembly.push_str("add x8, x9, x8\n");
            assembly.push_str("ldr x8, [x8]\n");
            store_slot(assembly, 8, dst.0, slots);
        }
        Instruction::ArrayStore(_, _, _) => {}
        Instruction::Return(value, ty) => {
            if let Some(value) = value {
                load_operand(assembly, value.clone(), slots);
                assembly.push_str("mov x0, x8\n");
            } else {
                assembly.push_str("mov x0, #0\n");
            }
            assembly.push_str("mov sp, x29\nldp x29, x30, [sp], #16\nret\n");
            let _ = ty;
        }
    }
}

fn load_operand(assembly: &mut String, operand: Operand, slots: &HashMap<u32, i32>) {
    match operand {
        Operand::Value(id) => {
            assembly.push_str(&format!("ldr x8, [x29, #-{}]\n", slot(id.0, slots)))
        }
        Operand::I64(value) => assembly.push_str(&format!("mov x8, #{}\n", value)),
        Operand::F64(value) => assembly.push_str(&format!("ldr x8, ={value:?}\n")),
        Operand::Bool(value) => {
            assembly.push_str(&format!("mov x8, #{}\n", if value { 1 } else { 0 }))
        }
        Operand::String(value) => {
            let label = stable_string_label(&value);
            assembly.push_str(&format!("adrp x8, {label}@PAGE\n"));
            assembly.push_str(&format!("add x8, x8, {label}@PAGEOFF\n"));
        }
    }
}

fn store_slot(assembly: &mut String, register: u8, id: u32, slots: &HashMap<u32, i32>) {
    assembly.push_str(&format!(
        "str x{}, [x29, #-{}]\n",
        register,
        slot(id, slots)
    ));
}

fn slot(id: u32, slots: &HashMap<u32, i32>) -> i32 {
    let slot = slots.get(&id).copied().unwrap_or(id as i32 + 1);
    slot * 8 + 8
}

fn stable_string_label(value: &str) -> String {
    let hash = value.bytes().fold(0u64, |state, byte| {
        state.wrapping_mul(131).wrapping_add(byte as u64)
    });
    format!("_atom_string_{hash:x}")
}
