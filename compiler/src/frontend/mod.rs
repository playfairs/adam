use crate::diagnostics::Diagnostic;
use adam_air::{BinaryOp, Block, Function, Instruction, Module, Operand, Parameter, Type, ValueId};

#[derive(Clone, Debug, PartialEq)]
enum TokenKind {
    Identifier(String),
    Integer(i64),
    Float(f64),
    String(String),
    Character(char),
    Keyword(String),
    Symbol(String),
    End,
}

#[derive(Clone, Debug)]
struct Token {
    kind: TokenKind,
    line: usize,
    column: usize,
}

fn lex(text: &str) -> Result<Vec<Token>, Diagnostic> {
    let mut tokens = Vec::new();
    let mut chars = text.chars().peekable();
    let mut line = 1usize;
    let mut column = 1usize;
    while let Some(character) = chars.next() {
        if character == '\n' {
            line += 1;
            column = 1;
            continue;
        }
        if character.is_whitespace() {
            column += 1;
            continue;
        }
        let start_column = column;
        if character == '/' && chars.peek() == Some(&'/') {
            chars.next();
            column += 2;
            while let Some(next) = chars.next() {
                column += 1;
                if next == '\n' {
                    line += 1;
                    column = 1;
                    break;
                }
            }
            continue;
        }
        if character == '\'' {
            column += 1;
            let next = chars.next();
            if let Some(value) = next {
                column += 1;
                if chars.next() != Some('\'') {
                    return Err(Diagnostic::new(
                        line,
                        start_column,
                        "unterminated character literal",
                    ));
                }
                column += 1;
                tokens.push(Token {
                    kind: TokenKind::Character(value),
                    line,
                    column: start_column,
                });
            } else {
                return Err(Diagnostic::new(
                    line,
                    start_column,
                    "unterminated character literal",
                ));
            }
            continue;
        }
        if character == '"' {
            column += 1;
            let mut value = String::new();
            let mut closed = false;
            for next in chars.by_ref() {
                column += 1;
                if next == '"' {
                    closed = true;
                    break;
                }
                if next == '\n' {
                    return Err(Diagnostic::new(line, start_column, "unterminated string"));
                }
                value.push(next);
            }
            if !closed {
                return Err(Diagnostic::new(line, start_column, "unterminated string"));
            }
            tokens.push(Token {
                kind: TokenKind::String(value),
                line,
                column: start_column,
            });
            continue;
        }
        if character.is_ascii_digit() {
            if character == '0' {
                if let Some(prefix) = chars.peek().copied()
                    && matches!(prefix, 'x' | 'X' | 'b' | 'B')
                {
                    chars.next();
                    column += 1;
                    let mut digits = String::new();
                    while let Some(next) = chars.peek().copied() {
                        let valid = if prefix == 'x' || prefix == 'X' {
                            next.is_ascii_hexdigit()
                        } else {
                            next == '0' || next == '1'
                        };
                        if !valid {
                            break;
                        }
                        chars.next();
                        column += 1;
                        digits.push(next);
                    }
                    if digits.is_empty() {
                        return Err(Diagnostic::new(line, start_column, "invalid base literal"));
                    }
                    let value = if prefix == 'x' || prefix == 'X' {
                        i64::from_str_radix(&digits, 16)
                    } else {
                        i64::from_str_radix(&digits, 2)
                    };
                    let number = value
                        .map_err(|_| Diagnostic::new(line, start_column, "invalid base literal"))?;
                    tokens.push(Token {
                        kind: TokenKind::Integer(number),
                        line,
                        column: start_column,
                    });
                    column += 1;
                    continue;
                }
            }
            let mut value = character.to_string();
            let mut decimal = false;
            while let Some(next) = chars.peek().copied() {
                if next.is_ascii_digit() || (next == '.' && !decimal) {
                    chars.next();
                    column += 1;
                    if next == '.' {
                        decimal = true;
                    }
                    value.push(next);
                } else {
                    break;
                }
            }
            if decimal {
                let number = value.parse::<f64>().map_err(|_| {
                    Diagnostic::new(line, start_column, "invalid floating-point literal")
                })?;
                tokens.push(Token {
                    kind: TokenKind::Float(number),
                    line,
                    column: start_column,
                });
            } else {
                let number = value.parse::<i64>().map_err(|_| {
                    Diagnostic::new(line, start_column, "integer literal is too large")
                })?;
                tokens.push(Token {
                    kind: TokenKind::Integer(number),
                    line,
                    column: start_column,
                });
            }
            column += 1;
            continue;
        }
        if character.is_ascii_alphabetic() || character == '_' {
            let mut value = character.to_string();
            while let Some(next) = chars.peek().copied() {
                if next.is_ascii_alphanumeric() || next == '_' {
                    chars.next();
                    column += 1;
                    value.push(next);
                } else {
                    break;
                }
            }
            let kind = if matches!(
                value.as_str(),
                "fn" | "let"
                    | "mut"
                    | "return"
                    | "if"
                    | "else"
                    | "while"
                    | "for"
                    | "break"
                    | "continue"
                    | "loop"
                    | "struct"
                    | "enum"
                    | "pub"
                    | "private"
                    | "import"
                    | "true"
                    | "false"
                    | "void"
            ) {
                TokenKind::Keyword(value)
            } else {
                TokenKind::Identifier(value)
            };
            tokens.push(Token {
                kind,
                line,
                column: start_column,
            });
            column += 1;
            continue;
        }
        let mut symbol = character.to_string();
        if let Some(next) = chars.peek().copied() {
            let pair = format!("{character}{next}");
            if matches!(
                pair.as_str(),
                "==" | "!="
                    | "<="
                    | ">="
                    | "+="
                    | "-="
                    | "*="
                    | "/="
                    | "&&"
                    | "||"
                    | "<<"
                    | ">>"
                    | "->"
            ) {
                chars.next();
                column += 1;
                symbol = pair;
            }
        }
        tokens.push(Token {
            kind: TokenKind::Symbol(symbol),
            line,
            column: start_column,
        });
        column += 1;
    }
    tokens.push(Token {
        kind: TokenKind::End,
        line,
        column,
    });
    Ok(tokens)
}

#[derive(Clone, Debug)]
struct AstType {
    name: String,
    pointers: usize,
}

impl AstType {
    fn to_air(&self) -> Result<Type, String> {
        let mut ty = match self.name.as_str() {
            "i8" => Type::I8,
            "i16" => Type::I16,
            "i32" => Type::I32,
            "i64" => Type::I64,
            "u8" => Type::U8,
            "u16" => Type::U16,
            "u32" => Type::U32,
            "u64" => Type::U64,
            "f32" => Type::F32,
            "f64" => Type::F64,
            "bool" => Type::Bool,
            "void" => Type::Void,
            "str" | "string" => Type::String,
            _ => return Err(format!("unknown type '{}'", self.name)),
        };
        for _ in 0..self.pointers {
            ty = Type::Ptr(Box::new(ty));
        }
        Ok(ty)
    }
}

#[derive(Clone, Debug)]
enum Expr {
    Literal(Operand),
    Ident(String),
    Unary(String, Box<Expr>),
    Binary(String, Box<Expr>, Box<Expr>),
    Call(String, Vec<Expr>),
    QualifiedCall(String, String, Vec<Expr>),
}

#[derive(Clone, Debug)]
enum Statement {
    Let {
        name: String,
        ty: Option<AstType>,
        value: Option<Expr>,
    },
    Return(Option<Expr>),
    Expr(Expr),
    Assign(String, String, Expr),
    If(Expr, Vec<Statement>, Option<Vec<Statement>>),
    While(Expr, Vec<Statement>),
    Loop(Vec<Statement>),
    For(Box<Statement>, Expr, Box<Statement>, Vec<Statement>),
    Break,
    Continue,
    Block(Vec<Statement>),
}

#[derive(Clone, Debug)]
struct ParameterAst {
    name: String,
    ty: AstType,
}

#[derive(Clone, Debug)]
struct FunctionAst {
    name: String,
    parameters: Vec<ParameterAst>,
    return_type: AstType,
    body: Vec<Statement>,
}

#[derive(Clone, Debug)]
struct Program {
    functions: Vec<FunctionAst>,
    imports: Vec<String>,
}

struct Parser {
    tokens: Vec<Token>,
    index: usize,
}

impl Parser {
    fn new(tokens: Vec<Token>) -> Self {
        Self { tokens, index: 0 }
    }

    fn current(&self) -> &Token {
        &self.tokens[self.index]
    }

    fn error(&self, message: &str) -> Diagnostic {
        let token = self.current();
        Diagnostic::new(token.line, token.column, message)
    }

    fn advance(&mut self) -> Token {
        let token = self.tokens[self.index].clone();
        if self.index + 1 < self.tokens.len() {
            self.index += 1;
        }
        token
    }

    fn is_symbol(&self, value: &str) -> bool {
        matches!(&self.current().kind, TokenKind::Symbol(symbol) if symbol == value)
    }

    fn is_keyword(&self, value: &str) -> bool {
        matches!(&self.current().kind, TokenKind::Keyword(keyword) if keyword == value)
    }

    fn identifier(&mut self) -> Result<String, Diagnostic> {
        match self.current().kind.clone() {
            TokenKind::Identifier(value) => {
                self.advance();
                Ok(value)
            }
            _ => Err(self.error("expected identifier")),
        }
    }

    fn consume_symbol(&mut self, value: &str) -> Result<(), Diagnostic> {
        if self.is_symbol(value) {
            self.advance();
            Ok(())
        } else {
            Err(self.error(&format!("expected '{value}'")))
        }
    }

    fn parse_type(&mut self) -> Result<AstType, Diagnostic> {
        let name = match self.current().kind.clone() {
            TokenKind::Identifier(value) => {
                self.advance();
                value
            }
            _ => return Err(self.error("expected type")),
        };
        let mut pointers = 0;
        while self.is_symbol("*") {
            self.advance();
            pointers += 1;
        }
        Ok(AstType { name, pointers })
    }

    fn parse_program(&mut self) -> Result<Program, Diagnostic> {
        let mut functions = Vec::new();
        let mut imports = Vec::new();
        while !matches!(self.current().kind, TokenKind::End) {
            if self.is_keyword("pub") || self.is_keyword("private") {
                self.advance();
            }
            if self.is_keyword("import") {
                self.advance();
                let mut path = String::new();
                loop {
                    let name = self.identifier()?;
                    if !path.is_empty() {
                        path.push('.');
                    }
                    path.push_str(&name);
                    if self.is_symbol(".") {
                        self.advance();
                        continue;
                    }
                    break;
                }
                imports.push(path);
                self.consume_symbol(";")?;
                continue;
            }
            if self.is_keyword("struct") {
                self.advance();
                self.identifier()?;
                self.consume_symbol("{")?;
                let mut depth = 1;
                while depth > 0 && !matches!(self.current().kind, TokenKind::End) {
                    if self.is_symbol("{") {
                        depth += 1;
                    }
                    if self.is_symbol("}") {
                        depth -= 1;
                    }
                    self.advance();
                }
                continue;
            }
            if self.is_keyword("enum") {
                self.advance();
                self.identifier()?;
                self.consume_symbol("{")?;
                let mut depth = 1;
                while depth > 0 && !matches!(self.current().kind, TokenKind::End) {
                    if self.is_symbol("{") {
                        depth += 1;
                    }
                    if self.is_symbol("}") {
                        depth -= 1;
                    }
                    self.advance();
                }
                continue;
            }
            if !self.is_keyword("fn") {
                return Err(self.error("expected function, struct, enum, or import"));
            }
            functions.push(self.parse_function()?);
        }
        Ok(Program { functions, imports })
    }

    fn parse_function(&mut self) -> Result<FunctionAst, Diagnostic> {
        self.advance();
        let name = self.identifier()?;
        self.consume_symbol("(")?;
        let mut parameters = Vec::new();
        if !self.is_symbol(")") {
            loop {
                let mutable = if matches!(self.current().kind, TokenKind::Keyword(ref keyword) if keyword == "mut")
                {
                    self.advance();
                    true
                } else {
                    false
                };
                let first = self.identifier()?;
                let ty = if self.is_symbol(":") {
                    self.advance();
                    let ty = self.parse_type()?;
                    AstType {
                        pointers: ty.pointers,
                        name: ty.name,
                    }
                } else if !mutable {
                    let ty = self.parse_type()?;
                    AstType {
                        pointers: ty.pointers,
                        name: ty.name,
                    }
                } else {
                    AstType {
                        name: "i32".into(),
                        pointers: 0,
                    }
                };
                let (parameter_name, parameter_type) = if first.contains('.') {
                    (first, ty)
                } else if self.is_symbol(":") {
                    (first, ty)
                } else {
                    (first, ty)
                };
                parameters.push(ParameterAst {
                    name: parameter_name,
                    ty: parameter_type,
                });
                if !self.is_symbol(",") {
                    break;
                }
                self.advance();
            }
        }
        self.consume_symbol(")")?;
        let return_type = if self.is_symbol("->") {
            self.advance();
            self.parse_type()?
        } else {
            AstType {
                name: "void".into(),
                pointers: 0,
            }
        };
        self.consume_symbol("{")?;
        let body = self.parse_block()?;
        Ok(FunctionAst {
            name,
            parameters,
            return_type,
            body,
        })
    }

    fn parse_block(&mut self) -> Result<Vec<Statement>, Diagnostic> {
        let mut statements = Vec::new();
        while !self.is_symbol("}") && !matches!(self.current().kind, TokenKind::End) {
            statements.push(self.parse_statement()?);
        }
        self.consume_symbol("}")?;
        Ok(statements)
    }

    fn parse_statement(&mut self) -> Result<Statement, Diagnostic> {
        if self.is_keyword("let") {
            self.advance();
            if self.is_keyword("mut") {
                self.advance();
            }
            let name = self.identifier()?;
            let ty = if self.is_symbol(":") {
                self.advance();
                Some(self.parse_type()?)
            } else {
                None
            };
            let value = if self.is_symbol("=") {
                self.advance();
                Some(self.parse_expression()?)
            } else {
                None
            };
            self.consume_symbol(";")?;
            return Ok(Statement::Let { name, ty, value });
        }
        if self.is_keyword("return") {
            self.advance();
            let value = if self.is_symbol(";") {
                None
            } else {
                Some(self.parse_expression()?)
            };
            self.consume_symbol(";")?;
            return Ok(Statement::Return(value));
        }
        if self.is_keyword("if") {
            self.advance();
            self.consume_symbol("(")?;
            let condition = self.parse_expression()?;
            self.consume_symbol(")")?;
            self.consume_symbol("{")?;
            let then = self.parse_block()?;
            let otherwise = if self.is_keyword("else") {
                self.advance();
                self.consume_symbol("{")?;
                Some(self.parse_block()?)
            } else {
                None
            };
            return Ok(Statement::If(condition, then, otherwise));
        }
        if self.is_keyword("while") {
            self.advance();
            self.consume_symbol("(")?;
            let condition = self.parse_expression()?;
            self.consume_symbol(")")?;
            self.consume_symbol("{")?;
            let body = self.parse_block()?;
            return Ok(Statement::While(condition, body));
        }
        if self.is_keyword("loop") {
            self.advance();
            self.consume_symbol("{")?;
            let body = self.parse_block()?;
            return Ok(Statement::Loop(body));
        }
        if self.is_keyword("for") {
            self.advance();
            self.consume_symbol("(")?;
            let init = if self.is_symbol(";") {
                self.advance();
                Statement::Expr(Expr::Literal(Operand::Bool(true)))
            } else {
                let statement = self.parse_statement()?;
                statement
            };
            let condition = if self.is_symbol(";") {
                Expr::Literal(Operand::Bool(true))
            } else {
                self.parse_expression()?
            };
            self.consume_symbol(";")?;
            let post = if self.is_symbol(")") {
                Statement::Expr(Expr::Literal(Operand::Bool(true)))
            } else {
                let expression = self.parse_expression()?;
                Statement::Expr(expression)
            };
            self.consume_symbol(")")?;
            self.consume_symbol("{")?;
            let body = self.parse_block()?;
            return Ok(Statement::For(
                Box::new(init),
                condition,
                Box::new(post),
                body,
            ));
        }
        if self.is_keyword("break") {
            self.advance();
            self.consume_symbol(";")?;
            return Ok(Statement::Break);
        }
        if self.is_keyword("continue") {
            self.advance();
            self.consume_symbol(";")?;
            return Ok(Statement::Continue);
        }
        if self.is_symbol("{") {
            self.advance();
            let body = self.parse_block()?;
            return Ok(Statement::Block(body));
        }
        if matches!(self.current().kind, TokenKind::Identifier(ref name) if name == "main") && false
        {
            return Err(self.error("invalid statement"));
        }
        if let TokenKind::Identifier(name) = self.current().kind.clone() {
            self.advance();
            if self.is_symbol("=")
                || matches!(&self.current().kind, TokenKind::Symbol(symbol) if symbol.ends_with('='))
            {
                let operator = match &self.current().kind {
                    TokenKind::Symbol(symbol) => symbol.clone(),
                    _ => "=".into(),
                };
                self.advance();
                let value = self.parse_expression()?;
                self.consume_symbol(";")?;
                return Ok(Statement::Assign(name, operator, value));
            }
            self.index -= 1;
        }
        let expression = self.parse_expression()?;
        self.consume_symbol(";")?;
        Ok(Statement::Expr(expression))
    }

    fn parse_expression(&mut self) -> Result<Expr, Diagnostic> {
        self.parse_or()
    }

    fn parse_or(&mut self) -> Result<Expr, Diagnostic> {
        let mut left = self.parse_and()?;
        while self.is_symbol("||") {
            self.advance();
            left = Expr::Binary("||".into(), Box::new(left), Box::new(self.parse_and()?));
        }
        Ok(left)
    }

    fn parse_and(&mut self) -> Result<Expr, Diagnostic> {
        let mut left = self.parse_equality()?;
        while self.is_symbol("&&") {
            self.advance();
            left = Expr::Binary(
                "&&".into(),
                Box::new(left),
                Box::new(self.parse_equality()?),
            );
        }
        Ok(left)
    }

    fn parse_equality(&mut self) -> Result<Expr, Diagnostic> {
        let mut left = self.parse_comparison()?;
        while self.is_symbol("==") || self.is_symbol("!=") {
            let operator = match &self.current().kind {
                TokenKind::Symbol(symbol) => symbol.clone(),
                _ => unreachable!(),
            };
            self.advance();
            left = Expr::Binary(operator, Box::new(left), Box::new(self.parse_comparison()?));
        }
        while matches!(
            &self.current().kind,
            TokenKind::Symbol(symbol)
                if matches!(symbol.as_str(), "&" | "|" | "^" | "<<" | ">>")
        ) {
            let operator = match &self.current().kind {
                TokenKind::Symbol(symbol) => symbol.clone(),
                _ => unreachable!(),
            };
            self.advance();
            left = Expr::Binary(operator, Box::new(left), Box::new(self.parse_comparison()?));
        }
        Ok(left)
    }

    fn parse_comparison(&mut self) -> Result<Expr, Diagnostic> {
        let mut left = self.parse_additive()?;
        if self.is_symbol("<")
            || self.is_symbol("<=")
            || self.is_symbol(">")
            || self.is_symbol(">=")
        {
            let operator = match &self.current().kind {
                TokenKind::Symbol(symbol) => symbol.clone(),
                _ => unreachable!(),
            };
            self.advance();
            left = Expr::Binary(operator, Box::new(left), Box::new(self.parse_additive()?));
        }
        Ok(left)
    }

    fn parse_additive(&mut self) -> Result<Expr, Diagnostic> {
        let mut left = self.parse_multiplicative()?;
        while self.is_symbol("+") || self.is_symbol("-") {
            let operator = match &self.current().kind {
                TokenKind::Symbol(symbol) => symbol.clone(),
                _ => unreachable!(),
            };
            self.advance();
            left = Expr::Binary(
                operator,
                Box::new(left),
                Box::new(self.parse_multiplicative()?),
            );
        }
        Ok(left)
    }

    fn parse_multiplicative(&mut self) -> Result<Expr, Diagnostic> {
        let mut left = self.parse_unary()?;
        while self.is_symbol("*") || self.is_symbol("/") {
            let operator = match &self.current().kind {
                TokenKind::Symbol(symbol) => symbol.clone(),
                _ => unreachable!(),
            };
            self.advance();
            left = Expr::Binary(operator, Box::new(left), Box::new(self.parse_unary()?));
        }
        Ok(left)
    }

    fn parse_unary(&mut self) -> Result<Expr, Diagnostic> {
        if self.is_symbol("-") || self.is_symbol("!") || self.is_symbol("&") {
            let operator = match &self.current().kind {
                TokenKind::Symbol(symbol) => symbol.clone(),
                _ => unreachable!(),
            };
            self.advance();
            return Ok(Expr::Unary(operator, Box::new(self.parse_unary()?)));
        }
        self.parse_primary()
    }

    fn parse_primary(&mut self) -> Result<Expr, Diagnostic> {
        match self.current().kind.clone() {
            TokenKind::Integer(value) => {
                self.advance();
                Ok(Expr::Literal(Operand::I64(value)))
            }
            TokenKind::Float(value) => {
                self.advance();
                Ok(Expr::Literal(Operand::F64(value)))
            }
            TokenKind::String(value) => {
                self.advance();
                Ok(Expr::Literal(Operand::String(value)))
            }
            TokenKind::Character(value) => {
                self.advance();
                Ok(Expr::Literal(Operand::I64(value as i64)))
            }
            TokenKind::Keyword(keyword) if keyword == "true" || keyword == "false" => {
                self.advance();
                Ok(Expr::Literal(Operand::Bool(keyword == "true")))
            }
            TokenKind::Identifier(name) => {
                self.advance();
                if self.is_symbol("(") {
                    self.advance();
                    let mut arguments = Vec::new();
                    if !self.is_symbol(")") {
                        loop {
                            arguments.push(self.parse_expression()?);
                            if !self.is_symbol(",") {
                                break;
                            }
                            self.advance();
                        }
                    }
                    self.consume_symbol(")")?;
                    Ok(Expr::Call(name, arguments))
                } else if self.is_symbol(".") {
                    self.advance();
                    let field = self.identifier()?;
                    if self.is_symbol("(") {
                        self.advance();
                        let mut arguments = Vec::new();
                        if !self.is_symbol(")") {
                            loop {
                                arguments.push(self.parse_expression()?);
                                if !self.is_symbol(",") {
                                    break;
                                }
                                self.advance();
                            }
                        }
                        self.consume_symbol(")")?;
                        return Ok(Expr::QualifiedCall(name, field, arguments));
                    }
                    Err(Diagnostic::new(
                        self.current().line,
                        self.current().column,
                        "struct field expressions are not implemented",
                    ))
                } else {
                    Ok(Expr::Ident(name))
                }
            }
            TokenKind::Symbol(symbol) if symbol == "(" => {
                self.advance();
                let expression = self.parse_expression()?;
                self.consume_symbol(")")?;
                Ok(expression)
            }
            _ => Err(self.error("expected expression")),
        }
    }
}

pub fn compile(text: &str) -> Result<Module, Diagnostic> {
    let tokens = lex(text)?;
    let mut parser = Parser::new(tokens);
    let program = parser.parse_program()?;
    lower_program(program).map_err(|message| Diagnostic::new(1, 1, &message))
}

fn lower_program(program: Program) -> Result<Module, String> {
    let mut module = Module {
        name: "atom".into(),
        functions: Vec::new(),
    };
    for import in &program.imports {
        if !matches!(
            import.as_str(),
            "std.io" | "std.memory" | "std.math" | "std.strings" | "std.process" | "std.core"
        ) {
            return Err(format!("unknown standard module '{import}'"));
        }
    }
    for function in program.functions {
        let return_type = function.return_type.to_air()?;
        let parameters = function
            .parameters
            .iter()
            .map(|parameter| {
                Ok(Parameter {
                    name: parameter.name.clone(),
                    ty: parameter.ty.to_air()?,
                })
            })
            .collect::<Result<Vec<_>, String>>()?;
        let mut lower = Lowerer::new(function.name.clone(), parameters, return_type);
        lower.lower_statements(&function.body)?;
        if lower
            .current_block()
            .instructions
            .last()
            .is_none_or(|instruction| {
                !matches!(
                    instruction,
                    Instruction::Return(_, _)
                        | Instruction::Branch(_)
                        | Instruction::CondBranch(_, _, _)
                )
            })
        {
            lower
                .current_block()
                .instructions
                .push(Instruction::Return(None, None));
        }
        module.functions.push(lower.function);
    }
    if module.functions.is_empty() {
        return Err("program contains no functions".into());
    }
    Ok(module)
}

struct Lowerer {
    function: Function,
    next_value: u32,
    next_block: u32,
    variables: std::collections::HashMap<String, ValueId>,
    loop_exit: Option<String>,
    loop_continue: Option<String>,
    active_block: usize,
}

impl Lowerer {
    fn new(name: String, parameters: Vec<Parameter>, return_type: Type) -> Self {
        let mut variables = std::collections::HashMap::new();
        let mut next_value = 0;
        for parameter in &parameters {
            variables.insert(parameter.name.clone(), ValueId(next_value));
            next_value += 1;
        }
        let mut entry = Block::new("entry");
        entry.instructions = parameters
            .iter()
            .enumerate()
            .map(|(index, parameter)| {
                Instruction::Alloca(ValueId(index as u32), parameter.ty.clone())
            })
            .collect();
        Self {
            function: Function {
                name,
                parameters,
                return_type,
                blocks: vec![entry],
            },
            next_value,
            next_block: 1,
            variables,
            loop_exit: None,
            loop_continue: None,
            active_block: 0,
        }
    }

    fn current_block(&mut self) -> &mut Block {
        &mut self.function.blocks[self.active_block]
    }

    fn new_value(&mut self) -> ValueId {
        let value = ValueId(self.next_value);
        self.next_value += 1;
        value
    }

    fn new_block(&mut self, prefix: &str) -> String {
        let name = format!("{prefix}{}", self.next_block);
        self.next_block += 1;
        self.function.blocks.push(Block::new(name.clone()));
        name
    }

    fn lower_statements(&mut self, statements: &[Statement]) -> Result<(), String> {
        for statement in statements {
            match statement {
                Statement::Let { name, ty, value } => {
                    let ty = match ty {
                        Some(ty) => ty.to_air()?,
                        None => Type::I32,
                    };
                    let slot = self.new_value();
                    self.current_block()
                        .instructions
                        .push(Instruction::Alloca(slot, ty.clone()));
                    self.variables.insert(name.clone(), slot);
                    if let Some(value) = value {
                        let operand = self.lower_expr(value)?;
                        let id = operand_to_value(self, operand, ty.clone())?;
                        self.current_block()
                            .instructions
                            .push(Instruction::Store(slot, id));
                    }
                }
                Statement::Return(value) => {
                    let operand = match value {
                        Some(expr) => Some(self.lower_expr(expr)?),
                        None => None,
                    };
                    let ty = if operand.is_some() {
                        Some(self.function.return_type.clone())
                    } else {
                        None
                    };
                    self.current_block()
                        .instructions
                        .push(Instruction::Return(operand, ty));
                }
                Statement::Expr(expr) => {
                    self.lower_expr(expr)?;
                }
                Statement::Assign(name, operator, expr) => {
                    let slot = self
                        .variables
                        .get(name)
                        .copied()
                        .ok_or_else(|| format!("undefined variable '{name}'"))?;
                    let value = self.lower_expr(expr)?;
                    if operator == "=" {
                        let id = operand_to_value(self, value, Type::I32)?;
                        self.current_block()
                            .instructions
                            .push(Instruction::Store(slot, id));
                    } else {
                        let base = operand_to_value(self, Operand::Value(slot), Type::I32)?;
                        let right = operand_to_value(self, value, Type::I32)?;
                        let binary = match operator.as_str() {
                            "+=" => BinaryOp::Add,
                            "-=" => BinaryOp::Sub,
                            "*=" => BinaryOp::Mul,
                            "/=" => BinaryOp::Div,
                            _ => {
                                return Err(format!(
                                    "unsupported assignment operator '{operator}'"
                                ));
                            }
                        };
                        let dst = self.new_value();
                        self.current_block().instructions.push(Instruction::Binary(
                            dst,
                            Type::I32,
                            binary,
                            Operand::Value(base),
                            Operand::Value(right),
                        ));
                        self.current_block()
                            .instructions
                            .push(Instruction::Store(slot, dst));
                    }
                }
                Statement::If(condition, then, otherwise) => {
                    let condition_operand = self.lower_expr(condition)?;
                    let condition = operand_to_value(self, condition_operand, Type::Bool)?;
                    let then_name = self.new_block("then");
                    let exit_name = self.new_block("exit");
                    let else_name = if otherwise.is_some() {
                        self.new_block("else")
                    } else {
                        exit_name.clone()
                    };
                    self.current_block()
                        .instructions
                        .push(Instruction::CondBranch(
                            Operand::Value(condition),
                            then_name.clone(),
                            else_name.clone(),
                        ));
                    self.active_block = self
                        .function
                        .blocks
                        .iter()
                        .position(|block| block.name == then_name)
                        .ok_or("missing then block")?;
                    self.lower_statements(then)?;
                    if !block_terminated(self.current_block()) {
                        self.current_block()
                            .instructions
                            .push(Instruction::Branch(exit_name.clone()));
                    }
                    if let Some(otherwise) = otherwise {
                        self.active_block = self
                            .function
                            .blocks
                            .iter()
                            .position(|block| block.name == else_name)
                            .ok_or("missing else block")?;
                        self.lower_statements(otherwise)?;
                        if !block_terminated(self.current_block()) {
                            self.current_block()
                                .instructions
                                .push(Instruction::Branch(exit_name.clone()));
                        }
                    }
                    self.active_block = self
                        .function
                        .blocks
                        .iter()
                        .position(|block| block.name == exit_name)
                        .ok_or("missing exit block")?;
                }
                Statement::While(condition, body) => {
                    let condition_name = self.new_block("while");
                    let body_name = self.new_block("body");
                    let exit_name = self.new_block("exit");
                    self.current_block()
                        .instructions
                        .push(Instruction::Branch(condition_name.clone()));
                    self.active_block = self
                        .function
                        .blocks
                        .iter()
                        .position(|block| block.name == condition_name)
                        .ok_or("missing while block")?;
                    let condition_operand = self.lower_expr(condition)?;
                    let condition = operand_to_value(self, condition_operand, Type::Bool)?;
                    self.current_block()
                        .instructions
                        .push(Instruction::CondBranch(
                            Operand::Value(condition),
                            body_name.clone(),
                            exit_name.clone(),
                        ));
                    self.active_block = self
                        .function
                        .blocks
                        .iter()
                        .position(|block| block.name == body_name)
                        .ok_or("missing body block")?;
                    let old_exit = self.loop_exit.take();
                    let old_continue = self.loop_continue.take();
                    self.loop_exit = Some(exit_name.clone());
                    self.loop_continue = Some(condition_name.clone());
                    self.lower_statements(body)?;
                    self.loop_exit = old_exit;
                    self.loop_continue = old_continue;
                    if !block_terminated(self.current_block()) {
                        self.current_block()
                            .instructions
                            .push(Instruction::Branch(condition_name));
                    }
                    self.active_block = self
                        .function
                        .blocks
                        .iter()
                        .position(|block| block.name == exit_name)
                        .ok_or("missing exit block")?;
                }
                Statement::Loop(body) => {
                    let body_name = self.new_block("loop_body");
                    let exit_name = self.new_block("loop_exit");
                    self.current_block()
                        .instructions
                        .push(Instruction::Branch(body_name.clone()));
                    self.active_block = self
                        .function
                        .blocks
                        .iter()
                        .position(|block| block.name == body_name)
                        .ok_or("missing loop body")?;
                    let old_exit = self.loop_exit.take();
                    let old_continue = self.loop_continue.take();
                    self.loop_exit = Some(exit_name.clone());
                    self.loop_continue = Some(body_name.clone());
                    self.lower_statements(body)?;
                    self.loop_exit = old_exit;
                    self.loop_continue = old_continue;
                    if !block_terminated(self.current_block()) {
                        self.current_block()
                            .instructions
                            .push(Instruction::Branch(body_name));
                    }
                    self.active_block = self
                        .function
                        .blocks
                        .iter()
                        .position(|block| block.name == exit_name)
                        .ok_or("missing loop exit")?;
                }
                Statement::For(init, condition, post, body) => {
                    self.lower_statements(std::slice::from_ref(init.as_ref()))?;
                    let condition_name = self.new_block("for_condition");
                    let body_name = self.new_block("for_body");
                    let post_name = self.new_block("for_post");
                    let exit_name = self.new_block("for_exit");
                    self.current_block()
                        .instructions
                        .push(Instruction::Branch(condition_name.clone()));
                    self.active_block = self
                        .function
                        .blocks
                        .iter()
                        .position(|block| block.name == condition_name)
                        .ok_or("missing for condition")?;
                    let condition_operand = self.lower_expr(condition)?;
                    let condition = operand_to_value(self, condition_operand, Type::Bool)?;
                    self.current_block()
                        .instructions
                        .push(Instruction::CondBranch(
                            Operand::Value(condition),
                            body_name.clone(),
                            exit_name.clone(),
                        ));
                    self.active_block = self
                        .function
                        .blocks
                        .iter()
                        .position(|block| block.name == body_name)
                        .ok_or("missing for body")?;
                    let old_exit = self.loop_exit.take();
                    let old_continue = self.loop_continue.take();
                    self.loop_exit = Some(exit_name.clone());
                    self.loop_continue = Some(post_name.clone());
                    self.lower_statements(body)?;
                    self.loop_exit = old_exit;
                    self.loop_continue = old_continue;
                    if !block_terminated(self.current_block()) {
                        self.current_block()
                            .instructions
                            .push(Instruction::Branch(post_name.clone()));
                    }
                    self.active_block = self
                        .function
                        .blocks
                        .iter()
                        .position(|block| block.name == post_name)
                        .ok_or("missing for post")?;
                    self.lower_statements(std::slice::from_ref(post.as_ref()))?;
                    if !block_terminated(self.current_block()) {
                        self.current_block()
                            .instructions
                            .push(Instruction::Branch(condition_name));
                    }
                    self.active_block = self
                        .function
                        .blocks
                        .iter()
                        .position(|block| block.name == exit_name)
                        .ok_or("missing for exit")?;
                }
                Statement::Break => {
                    let exit = self.loop_exit.clone().ok_or("break outside loop")?;
                    self.current_block()
                        .instructions
                        .push(Instruction::Branch(exit));
                }
                Statement::Continue => {
                    let target = self.loop_continue.clone().ok_or("continue outside loop")?;
                    self.current_block()
                        .instructions
                        .push(Instruction::Branch(target));
                }
                Statement::Block(body) => self.lower_statements(body)?,
            }
        }
        Ok(())
    }

    fn lower_expr(&mut self, expr: &Expr) -> Result<Operand, String> {
        match expr {
            Expr::Literal(value) => match value {
                Operand::String(text) => {
                    let dst = self.new_value();
                    self.current_block()
                        .instructions
                        .push(Instruction::StringConst(dst, text.clone()));
                    Ok(Operand::Value(dst))
                }
                Operand::I64(_) | Operand::F64(_) | Operand::Bool(_) => Ok(value.clone()),
                Operand::Value(_) => Ok(value.clone()),
            },
            Expr::Ident(name) => {
                let slot = self
                    .variables
                    .get(name)
                    .copied()
                    .ok_or_else(|| format!("undefined variable '{name}'"))?;
                let value = self.new_value();
                self.current_block()
                    .instructions
                    .push(Instruction::Load(value, Type::I32, slot));
                Ok(Operand::Value(value))
            }
            Expr::Unary(operator, operand) => {
                let operand_value = self.lower_expr(operand)?;
                let operand = operand_to_value(self, operand_value, Type::I32)?;
                let dst = self.new_value();
                self.current_block().instructions.push(Instruction::Unary(
                    dst,
                    Type::I32,
                    operator.clone(),
                    Operand::Value(operand),
                ));
                Ok(Operand::Value(dst))
            }
            Expr::QualifiedCall(module, name, arguments) => {
                let mut arguments_lowered = Vec::new();
                for argument in arguments {
                    let lowered = self.lower_expr(argument)?;
                    arguments_lowered.push(lowered);
                    if module == "io"
                        && matches!(name.as_str(), "println" | "print" | "eprintln")
                        && let Expr::Literal(Operand::String(text)) = argument
                    {
                        arguments_lowered.push(Operand::I64(text.len() as i64));
                    }
                }
                let dst = self.new_value();
                let symbol = match module.as_str() {
                    "io" => format!("atom_std_io_{name}"),
                    "math" => format!("atom_std_math_{name}"),
                    "memory" => format!("atom_std_memory_{name}"),
                    "strings" => format!("atom_std_strings_{name}"),
                    "process" => format!("atom_std_process_{name}"),
                    "core" => format!("atom_std_core_{name}"),
                    _ => return Err(format!("unknown imported module '{module}'")),
                };
                self.current_block().instructions.push(Instruction::Call(
                    dst,
                    Some(Type::I32),
                    symbol,
                    arguments_lowered,
                ));
                Ok(Operand::Value(dst))
            }
            Expr::Binary(operator, left, right) => {
                let left_operand = self.lower_expr(left)?;
                let right_operand = self.lower_expr(right)?;
                let left = operand_to_value(self, left_operand, Type::I32)?;
                let right = operand_to_value(self, right_operand, Type::I32)?;
                let dst = self.new_value();
                if matches!(operator.as_str(), "+" | "-" | "*" | "/") {
                    let op = match operator.as_str() {
                        "+" => BinaryOp::Add,
                        "-" => BinaryOp::Sub,
                        "*" => BinaryOp::Mul,
                        "/" => BinaryOp::Div,
                        _ => unreachable!(),
                    };
                    self.current_block().instructions.push(Instruction::Binary(
                        dst,
                        Type::I32,
                        op,
                        Operand::Value(left),
                        Operand::Value(right),
                    ));
                } else if matches!(operator.as_str(), "&" | "|" | "^" | "<<" | ">>") {
                    let op = match operator.as_str() {
                        "&" => BinaryOp::BitAnd,
                        "|" => BinaryOp::BitOr,
                        "^" => BinaryOp::BitXor,
                        "<<" => BinaryOp::Shl,
                        ">>" => BinaryOp::Shr,
                        _ => unreachable!(),
                    };
                    self.current_block().instructions.push(Instruction::Binary(
                        dst,
                        Type::I32,
                        op,
                        Operand::Value(left),
                        Operand::Value(right),
                    ));
                } else if matches!(operator.as_str(), "&&" | "||") {
                    let op = if operator == "&&" {
                        BinaryOp::And
                    } else {
                        BinaryOp::Or
                    };
                    self.current_block().instructions.push(Instruction::Binary(
                        dst,
                        Type::Bool,
                        op,
                        Operand::Value(left),
                        Operand::Value(right),
                    ));
                } else {
                    self.current_block().instructions.push(Instruction::Compare(
                        dst,
                        Type::I32,
                        operator.clone(),
                        Operand::Value(left),
                        Operand::Value(right),
                    ));
                }
                Ok(Operand::Value(dst))
            }
            Expr::Call(name, arguments) => {
                let arguments = arguments
                    .iter()
                    .map(|argument| self.lower_expr(argument))
                    .collect::<Result<Vec<_>, String>>()?;
                let dst = self.new_value();
                self.current_block().instructions.push(Instruction::Call(
                    dst,
                    Some(Type::I32),
                    name.clone(),
                    arguments,
                ));
                Ok(Operand::Value(dst))
            }
        }
    }
}

fn block_terminated(block: &Block) -> bool {
    block.instructions.last().is_some_and(|instruction| {
        matches!(
            instruction,
            Instruction::Return(_, _) | Instruction::Branch(_) | Instruction::CondBranch(_, _, _)
        )
    })
}

fn operand_to_value(lower: &mut Lowerer, operand: Operand, ty: Type) -> Result<ValueId, String> {
    match operand {
        Operand::Value(id) => Ok(id),
        Operand::I64(_) | Operand::F64(_) | Operand::Bool(_) | Operand::String(_) => {
            let id = lower.new_value();
            lower
                .current_block()
                .instructions
                .push(Instruction::Const(id, ty, operand));
            Ok(id)
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn compiles_atom_source() {
        let source = "fn main() -> i32 { return 10; }";
        let module = compile(source).expect("source should compile");
        assert_eq!(module.functions.len(), 1);
        assert!(adam_air::validate(&module).is_ok());
    }

    #[test]
    fn rejects_undefined_variable() {
        let source = "fn main() -> i32 { return missing; }";
        assert!(compile(source).is_err());
    }

    #[test]
    fn accepts_base_literals() {
        let module = compile("fn main() -> i32 { return 0x10 + 0b11; }")
            .expect("base literals should compile");
        assert_eq!(module.functions.len(), 1);
    }

    #[test]
    fn lowers_loop_and_character() {
        let source = "fn main() -> i32 { let mut value: i32 = 0; loop { value += 1; if (value >= 3) { break; } } return value; }";
        let module = compile(source).expect("loop should compile");
        assert!(module.functions[0].blocks.len() >= 4);
        assert!(adam_air::validate(&module).is_ok());
    }

    #[test]
    fn lowers_standard_io_import_and_string() {
        let source = "import std.io; fn main() -> i32 { io.println(\"Hello\"); return 0; }";
        let module = compile(source).expect("standard import should compile");
        let text = module.to_string();
        assert!(text.contains("atom_std_io_println"));
        assert!(text.contains("Hello"));
    }

    #[test]
    fn rejects_unknown_standard_import() {
        let source = "import std.unknown; fn main() -> i32 { return 0; }";
        assert!(compile(source).is_err());
    }
}
