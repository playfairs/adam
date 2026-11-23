use std::fmt;

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum Type {
    I8,
    I16,
    I32,
    I64,
    U8,
    U16,
    U32,
    U64,
    F32,
    F64,
    Bool,
    Void,
    Ptr(Box<Type>),
    String,
    Char,
    Array(Box<Type>, u64),
}

impl fmt::Display for Type {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::I8 => write!(f, "i8"),
            Self::I16 => write!(f, "i16"),
            Self::I32 => write!(f, "i32"),
            Self::I64 => write!(f, "i64"),
            Self::U8 => write!(f, "u8"),
            Self::U16 => write!(f, "u16"),
            Self::U32 => write!(f, "u32"),
            Self::U64 => write!(f, "u64"),
            Self::F32 => write!(f, "f32"),
            Self::F64 => write!(f, "f64"),
            Self::Bool => write!(f, "bool"),
            Self::Void => write!(f, "void"),
            Self::Ptr(inner) => write!(f, "{inner}*"),
            Self::String => write!(f, "str"),
            Self::Char => write!(f, "char"),
            Self::Array(element, length) => write!(f, "[{element}; {length}]"),
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, Hash)]
pub struct ValueId(pub u32);

#[derive(Clone, Debug, PartialEq)]
pub enum Operand {
    Value(ValueId),
    I64(i64),
    F64(f64),
    Bool(bool),
    String(String),
}

#[derive(Clone, Debug, PartialEq)]
pub enum BinaryOp {
    Add,
    Sub,
    Mul,
    Div,
    And,
    Or,
    BitAnd,
    BitOr,
    BitXor,
    Shl,
    Shr,
}

#[derive(Clone, Debug, PartialEq)]
pub enum Instruction {
    Const(ValueId, Type, Operand),
    Alloca(ValueId, Type),
    Load(ValueId, Type, ValueId),
    Store(ValueId, ValueId),
    Binary(ValueId, Type, BinaryOp, Operand, Operand),
    Compare(ValueId, Type, String, Operand, Operand),
    Unary(ValueId, Type, String, Operand),
    Call(ValueId, Option<Type>, String, Vec<Operand>),
    Branch(String),
    CondBranch(Operand, String, String),
    Return(Option<Operand>, Option<Type>),
    ArrayAlloca(ValueId, Type, u64),
    ArrayLoad(ValueId, Type, ValueId, Operand),
    ArrayStore(ValueId, Operand, Operand),
    StringConst(ValueId, String),
}

#[derive(Clone, Debug)]
pub struct Block {
    pub name: String,
    pub instructions: Vec<Instruction>,
}

impl Block {
    pub fn new(name: impl Into<String>) -> Self {
        Self {
            name: name.into(),
            instructions: Vec::new(),
        }
    }
}

#[derive(Clone, Debug)]
pub struct Parameter {
    pub name: String,
    pub ty: Type,
}

#[derive(Clone, Debug)]
pub struct Function {
    pub name: String,
    pub parameters: Vec<Parameter>,
    pub return_type: Type,
    pub blocks: Vec<Block>,
}

#[derive(Clone, Debug, Default)]
pub struct Module {
    pub name: String,
    pub functions: Vec<Function>,
}

pub fn validate(module: &Module) -> Result<(), String> {
    if module.functions.is_empty() {
        return Err("module contains no functions".to_string());
    }
    let mut function_names = std::collections::HashSet::new();
    let mut block_names = std::collections::HashSet::new();
    for function in &module.functions {
        if !function_names.insert(function.name.as_str()) {
            return Err(format!("duplicate function '{}'", function.name));
        }
        if function.blocks.is_empty() {
            return Err(format!("function '{}' has no basic blocks", function.name));
        }
        for block in &function.blocks {
            let qualified = format!("{}.{}", function.name, block.name);
            if !block_names.insert(qualified.clone()) {
                return Err(format!("duplicate block '{}'", qualified));
            }
            if let Some(last) = block.instructions.last()
                && matches!(
                    last,
                    Instruction::Return(_, _)
                        | Instruction::Branch(_)
                        | Instruction::CondBranch(_, _, _)
                )
            {
                match last {
                    Instruction::Branch(target) => {
                        if !function
                            .blocks
                            .iter()
                            .any(|candidate| candidate.name == *target)
                        {
                            return Err(format!(
                                "block '{}.{}' branches to missing block '{}'",
                                function.name, block.name, target
                            ));
                        }
                    }
                    Instruction::CondBranch(_, yes, no) => {
                        if !function
                            .blocks
                            .iter()
                            .any(|candidate| candidate.name == *yes)
                            || !function
                                .blocks
                                .iter()
                                .any(|candidate| candidate.name == *no)
                        {
                            return Err(format!(
                                "block '{}.{}' has a branch to a missing block",
                                function.name, block.name
                            ));
                        }
                    }
                    _ => {}
                }
                continue;
            }
            return Err(format!(
                "block '{}.{}' has no terminator",
                function.name, block.name
            ));
        }
    }
    Ok(())
}

impl fmt::Display for Module {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        for function in &self.functions {
            write!(f, "fn {}(", function.name)?;
            for (index, parameter) in function.parameters.iter().enumerate() {
                if index > 0 {
                    write!(f, ", ")?;
                }
                write!(f, "{}: {}", parameter.name, parameter.ty)?;
            }
            writeln!(f, ") -> {} {{", function.return_type)?;
            for block in &function.blocks {
                writeln!(f, "{}:", block.name)?;
                for instruction in &block.instructions {
                    writeln!(f, "    {}", instruction)?;
                }
            }
            writeln!(f, "}}")?;
        }
        Ok(())
    }
}

impl fmt::Display for Instruction {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            Self::Const(dst, ty, value) => {
                write!(f, "%{} = const {} {}", dst.0, ty, operand(value))
            }
            Self::Alloca(dst, ty) => write!(f, "%{} = alloca {}", dst.0, ty),
            Self::Load(dst, ty, address) => write!(f, "%{} = load {} %{}", dst.0, ty, address.0),
            Self::Store(address, value) => write!(f, "store %{} %{}", address.0, value.0),
            Self::Binary(dst, ty, op, left, right) => write!(
                f,
                "%{} = {}.{} {}, {}",
                dst.0,
                format!("{op:?}").to_lowercase(),
                ty,
                operand(left),
                operand(right)
            ),
            Self::Compare(dst, ty, op, left, right) => write!(
                f,
                "%{} = cmp {} {} {}, {}",
                dst.0,
                op,
                ty,
                operand(left),
                operand(right)
            ),
            Self::Unary(dst, ty, op, value) => {
                write!(f, "%{} = {}.{} {}", dst.0, op, ty, operand(value))
            }
            Self::Call(dst, ty, name, args) => {
                write!(f, "%{} = call ", dst.0)?;
                if let Some(ty) = ty {
                    write!(f, "{} ", ty)?;
                }
                write!(f, "@{}(", name)?;
                for (index, arg) in args.iter().enumerate() {
                    if index > 0 {
                        write!(f, ", ")?;
                    }
                    write!(f, "{}", operand(arg))?;
                }
                write!(f, ")")
            }
            Self::Branch(target) => write!(f, "br {}", target),
            Self::CondBranch(value, yes, no) => write!(f, "br {} {}, {}", operand(value), yes, no),
            Self::Return(value, ty) => {
                write!(f, "ret")?;
                if let (Some(value), Some(ty)) = (value, ty) {
                    write!(f, " {} {}", ty, operand(value))?;
                }
                Ok(())
            }
            Self::ArrayAlloca(dst, ty, length) => {
                write!(f, "%{} = arrayalloc {} [{}]", dst.0, ty, length)
            }
            Self::ArrayLoad(dst, ty, array, index) => {
                write!(
                    f,
                    "%{} = arrayload {} %{}[{}]",
                    dst.0,
                    ty,
                    array.0,
                    operand(index)
                )
            }
            Self::ArrayStore(array, index, value) => {
                write!(
                    f,
                    "arraystore %{}[{}] {}",
                    array.0,
                    operand(index),
                    operand(value)
                )
            }
            Self::StringConst(dst, value) => write!(f, "%{} = string \"{}\"", dst.0, value),
        }
    }
}

fn operand(value: &Operand) -> String {
    match value {
        Operand::Value(id) => format!("%{}", id.0),
        Operand::I64(value) => value.to_string(),
        Operand::F64(value) => value.to_string(),
        Operand::Bool(value) => value.to_string(),
        Operand::String(value) => format!("\"{}\"", value),
    }
}

pub fn constant_fold(module: &mut Module) {
    for function in &mut module.functions {
        for block in &mut function.blocks {
            for instruction in &mut block.instructions {
                if let Instruction::Binary(dst, ty, op, Operand::I64(left), Operand::I64(right)) =
                    instruction
                {
                    let value = match op {
                        BinaryOp::Add => left.wrapping_add(*right),
                        BinaryOp::Sub => left.wrapping_sub(*right),
                        BinaryOp::Mul => left.wrapping_mul(*right),
                        BinaryOp::Div if *right != 0 => left.wrapping_div(*right),
                        BinaryOp::BitAnd => *left & *right,
                        BinaryOp::BitOr => *left | *right,
                        BinaryOp::BitXor => *left ^ *right,
                        BinaryOp::Shl => left.wrapping_shl(*right as u32),
                        BinaryOp::Shr => left.wrapping_shr(*right as u32),
                        _ => continue,
                    };
                    *instruction = Instruction::Const(*dst, ty.clone(), Operand::I64(value));
                }
            }
        }
    }
}

pub fn eliminate_unreachable_blocks(module: &mut Module) {
    for function in &mut module.functions {
        if function.blocks.is_empty() {
            continue;
        }
        let mut reachable = vec![false; function.blocks.len()];
        reachable[0] = true;
        loop {
            let mut changed = false;
            for (index, block) in function.blocks.iter().enumerate() {
                if !reachable[index] {
                    continue;
                }
                for instruction in &block.instructions {
                    let targets = match instruction {
                        Instruction::Branch(target) => vec![target.as_str()],
                        Instruction::CondBranch(_, yes, no) => vec![yes.as_str(), no.as_str()],
                        _ => Vec::new(),
                    };
                    for target in targets {
                        if let Some(target_index) = function
                            .blocks
                            .iter()
                            .position(|candidate| candidate.name == target)
                        {
                            if !reachable[target_index] {
                                reachable[target_index] = true;
                                changed = true;
                            }
                        }
                    }
                }
            }
            if !changed {
                break;
            }
        }
        let mut index = 0;
        function.blocks.retain(|_| {
            let keep = reachable[index];
            index += 1;
            keep
        });
    }
}

pub fn dead_code_elimination(module: &mut Module) {
    for function in &mut module.functions {
        let mut used = std::collections::HashSet::new();
        for block in &function.blocks {
            for instruction in &block.instructions {
                match instruction {
                    Instruction::Binary(_, _, _, Operand::Value(left), Operand::Value(right))
                    | Instruction::Compare(_, _, _, Operand::Value(left), Operand::Value(right)) => {
                        used.insert(*left);
                        used.insert(*right);
                    }
                    Instruction::Store(_, right) => {
                        used.insert(*right);
                    }
                    Instruction::Load(_, _, address) => {
                        used.insert(*address);
                    }
                    Instruction::Return(Some(Operand::Value(value)), _) => {
                        used.insert(*value);
                    }
                    Instruction::CondBranch(Operand::Value(value), _, _) => {
                        used.insert(*value);
                    }
                    Instruction::Call(_, _, _, arguments) => {
                        for argument in arguments {
                            if let Operand::Value(value) = argument {
                                used.insert(*value);
                            }
                        }
                    }
                    _ => {}
                }
            }
        }
        for block in &mut function.blocks {
            block.instructions.retain(|instruction| match instruction {
                Instruction::Binary(dst, _, _, _, _)
                | Instruction::Compare(dst, _, _, _, _)
                | Instruction::Unary(dst, _, _, _)
                | Instruction::Load(dst, _, _)
                | Instruction::Call(dst, _, _, _) => used.contains(dst),
                _ => true,
            });
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn validates_complete_control_flow() {
        let mut module = Module {
            name: "test".into(),
            functions: Vec::new(),
        };
        module.functions.push(Function {
            name: "main".into(),
            parameters: Vec::new(),
            return_type: Type::I32,
            blocks: vec![Block {
                name: "entry".into(),
                instructions: vec![Instruction::Return(Some(Operand::I64(0)), Some(Type::I32))],
            }],
        });
        assert!(validate(&module).is_ok());
        assert!(module.to_string().contains("fn main"));
    }
}
