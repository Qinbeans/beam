//! Generates both halves of the object bindings from objects.api, then builds
//! beam and the C++ shim with the project's own CMakeLists.txt and links them.

use std::fmt::Write;
use std::path::{Path, PathBuf};
use std::{env, fs};

struct Class {
    doc: String,
    name: String,
    parent: String,
    container: bool,
    methods: Vec<Method>,
}

struct Method {
    /// Replaces the generated one, if there is any.
    doc: String,
    name: String,
    cpp_name: String,
    args: Vec<(String, String)>,
    callback: Option<String>,
    ret: Option<String>,
}

fn main() {
    println!("cargo::rerun-if-changed=build.rs");
    println!("cargo::rerun-if-changed=objects.api");
    println!("cargo::rerun-if-changed=src/shim.cpp");
    println!("cargo::rerun-if-changed=../CMakeLists.txt");
    println!("cargo::rerun-if-changed=../cmake");
    println!("cargo::rerun-if-changed=../include");
    println!("cargo::rerun-if-changed=../src");

    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let classes = parse(&fs::read_to_string("objects.api").unwrap());
    let generated = out.join("generated");
    fs::create_dir_all(&generated).unwrap();
    fs::write(generated.join("objects.inc"), generate_cpp(&classes)).unwrap();
    fs::write(out.join("objects.rs"), generate_rust(&classes)).unwrap();

    build_native(&generated);
}

fn build_native(generated: &Path) {
    // Always optimized: a debug build of the game should not mean a debug
    // build of the engine and raylib.
    let build = cmake::Config::new("..")
        .profile("Release")
        .define("BEAM_BUILD_RUST_BINDINGS", "ON")
        .define("BEAM_BUILD_PYTHON_BINDINGS", "OFF")
        .define("BEAM_BUILD_EXAMPLES", "OFF")
        .define("BEAM_RUST_GENERATED_DIR", generated)
        .build_target("beam_rust")
        .build()
        .join("build");

    let raylib = build.join("_deps/raylib-build/raylib");
    for dir in [&build, &raylib] {
        println!("cargo::rustc-link-search=native={}", dir.display());
        // Where multi-config generators (Visual Studio) put things.
        println!(
            "cargo::rustc-link-search=native={}",
            dir.join("Release").display()
        );
    }
    println!("cargo::rustc-link-lib=static=beam_rust");
    println!("cargo::rustc-link-lib=static=beam");
    // CMake uses an installed raylib when there is one and builds it otherwise.
    if raylib.exists() {
        println!("cargo::rustc-link-lib=static=raylib");
    } else {
        println!("cargo::rustc-link-lib=raylib");
    }

    let system: &[&str] = match env::var("CARGO_CFG_TARGET_OS").unwrap().as_str() {
        "windows" => &[
            "opengl32", "gdi32", "user32", "shell32", "winmm", "ws2_32", "wsock32",
        ],
        "macos" => {
            for framework in ["IOKit", "Cocoa", "OpenGL", "CoreAudio", "AudioToolbox"] {
                println!("cargo::rustc-link-lib=framework={framework}");
            }
            &["c++"]
        }
        _ => &["stdc++", "m", "dl", "pthread"],
    };
    for lib in system {
        println!("cargo::rustc-link-lib={lib}");
    }
}

// -- objects.api ------------------------------------------------------------

fn parse(text: &str) -> Vec<Class> {
    let mut classes: Vec<Class> = Vec::new();
    let mut doc = String::new();
    for (index, line) in text.lines().enumerate() {
        let line = line.trim();
        if line.is_empty() || line.starts_with('#') {
            continue;
        }
        if let Some(rest) = line.strip_prefix("///") {
            if !doc.is_empty() {
                doc.push('\n');
            }
            doc.push_str(rest.trim_start());
        } else if let Some(rest) = line.strip_prefix("class ") {
            let (name, parent) = rest.split_once(" : ").expect("class Name : Parent");
            classes.push(Class {
                doc: std::mem::take(&mut doc),
                name: name.to_owned(),
                parent: parent.to_owned(),
                container: false,
                methods: Vec::new(),
            });
        } else {
            let class = classes.last_mut().expect("method outside a class");
            if line == "container" {
                class.container = true;
            } else {
                let mut method = parse_method(line)
                    .unwrap_or_else(|| panic!("objects.api:{}: cannot parse {line:?}", index + 1));
                method.doc = std::mem::take(&mut doc);
                class.methods.push(method);
            }
        }
    }
    classes
}

fn parse_method(line: &str) -> Option<Method> {
    let (line, cpp_name) = match line.split_once(" = ") {
        Some((line, name)) => (line, Some(name.to_owned())),
        None => (line, None),
    };
    let (line, ret) = match line.split_once(" -> ") {
        Some((line, ret)) => (line, Some(ret.to_owned())),
        None => (line, None),
    };
    let (name, args) = line.strip_suffix(')')?.split_once('(')?;
    let callback = matches!(args, "event" | "update" | "button").then(|| args.to_owned());
    let args = if callback.is_some() || args.is_empty() {
        Vec::new()
    } else {
        args.split(", ")
            .map(|arg| {
                arg.split_once(": ")
                    .map(|(n, t)| (n.to_owned(), t.to_owned()))
            })
            .collect::<Option<_>>()?
    };
    Some(Method {
        doc: String::new(),
        cpp_name: cpp_name.unwrap_or_else(|| camel_case(name)),
        name: name.to_owned(),
        args,
        callback,
        ret,
    })
}

fn camel_case(snake: &str) -> String {
    let mut words = snake.split('_');
    let mut out = words.next().unwrap().to_owned();
    for word in words {
        out.push_str(&word[..1].to_uppercase());
        out.push_str(&word[1..]);
    }
    out
}

// -- C++ --------------------------------------------------------------------

fn cpp_type(ty: &str) -> &str {
    match ty {
        "f32" => "float",
        "i32" => "int",
        "usize" => "size_t",
        "String" => "std::string *",
        "Vec<String>" => "std::vector<std::string> *",
        "Matrix" => "::Matrix",
        "Ray" => "::Ray",
        other => other,
    }
}

fn generate_cpp(classes: &[Class]) -> String {
    let mut o = String::from("// Generated by build.rs from objects.api.\n");
    for Class {
        name: class,
        container,
        methods,
        ..
    } in classes
    {
        let stored = if *container {
            format!("Container<beam::{class}, beam::GameObject>")
        } else {
            format!("beam::{class}")
        };
        writeln!(
            o,
            "\nextern \"C\" bool beam_{class}_is(const NodePtr *self) {{\n  \
             return dynamic_cast<beam::{class} *>(self->get()) != nullptr;\n}}"
        )
        .unwrap();
        if *container {
            writeln!(
                o,
                "extern \"C\" bool beam_{class}_add(const NodePtr *self, const NodePtr *child) {{\n  \
                 return guard([&] {{ as<{stored}>(self).add(\
                 std::static_pointer_cast<beam::GameObject>(*child)); }});\n}}"
            )
            .unwrap();
        }
        for method in methods {
            let mut params = Vec::new();
            let mut values = Vec::new();
            for (name, ty) in &method.args {
                match ty.as_str() {
                    "str" => {
                        params.push(format!("Str {name}"));
                        values.push(format!("{name}.str()"));
                    }
                    "strs" => {
                        params.push(format!("const Str *{name}, size_t {name}_len"));
                        values.push(format!("strings({name}, {name}_len)"));
                    }
                    node if node.starts_with('&') => {
                        params.push(format!("const NodePtr *{name}"));
                        values.push(format!("as<beam::{}>({name})", &node[1..]));
                    }
                    plain => {
                        params.push(format!("{} {name}", cpp_type(plain)));
                        values.push(name.clone());
                    }
                }
            }
            if let Some(kind) = &method.callback {
                params.push("RawCallback callback".to_owned());
                values.push(format!("{kind}Callback<beam::{class}>(callback)"));
            }
            let values = values.join(", ");
            let body = if method.name == "new" {
                params.push("NodePtr **out".to_owned());
                format!("*out = make<{stored}>({values});")
            } else {
                params.insert(0, "const NodePtr *self".to_owned());
                let call = format!("as<beam::{class}>(self).{}({values})", method.cpp_name);
                match method.ret.as_deref() {
                    None => format!("{call};"),
                    Some(ret) => {
                        params.push(format!("{} *out", cpp_type(ret)));
                        match ret {
                            "String" => format!("*out = new std::string({call});"),
                            "Vec<String>" => {
                                format!("*out = new std::vector<std::string>({call});")
                            }
                            _ => format!("*out = {call};"),
                        }
                    }
                }
            };
            writeln!(
                o,
                "extern \"C\" bool beam_{class}_{}({}) {{\n  return guard([&] {{ {body} }});\n}}",
                method.name,
                params.join(", ")
            )
            .unwrap();
        }
    }
    o
}

// -- Rust -------------------------------------------------------------------

fn generate_rust(classes: &[Class]) -> String {
    let mut externs = String::new();
    let mut types = String::new();
    for class in classes {
        let name = &class.name;
        let parent = &class.parent;

        // Every ancestor, so `add(&button)` accepts anything that is a node.
        let mut ancestors = vec![name.as_str()];
        while let Some(next) = classes
            .iter()
            .find(|c| c.name == *ancestors.last().unwrap())
        {
            ancestors.push(&next.parent);
        }
        writeln!(
            types,
            "node_class!({:?}, {name}, {parent}, beam_{name}_is, [{}]);\nimpl {name} {{",
            class.doc,
            ancestors.join(", ")
        )
        .unwrap();
        writeln!(externs, "fn beam_{name}_is(this: *const NodePtr) -> bool;").unwrap();

        if class.container {
            writeln!(
                externs,
                "fn beam_{name}_add(this: *const NodePtr, child: *const NodePtr) -> bool;"
            )
            .unwrap();
            writeln!(
                types,
                "/// Adds a child and returns `self`, so calls can be chained. Added from a\n\
                 /// callback while this node is walking its children, the child joins at the\n\
                 /// end of that walk.\n\
                 #[track_caller]\n\
                 pub fn add(&self, child: &impl AsRef<GameObject>) -> &Self {{\n    \
                 check(unsafe {{ beam_{name}_add(self.raw(), child.as_ref().raw()) }});\n    self\n}}"
            )
            .unwrap();
        }
        for method in &class.methods {
            generate_rust_method(name, method, &mut externs, &mut types);
        }
        types.push_str("}\n\n");
    }
    format!("unsafe extern \"C\" {{\n{externs}}}\n\n{types}")
}

fn generate_rust_method(class: &str, method: &Method, externs: &mut String, types: &mut String) {
    let Method {
        doc: own_doc,
        name,
        cpp_name,
        args,
        callback,
        ret,
    } = method;
    let is_new = name == "new";
    let mut params = Vec::new();
    let mut ffi_params = Vec::new();
    let mut values = Vec::new();
    let mut setup = String::new();
    for (arg, ty) in args {
        match ty.as_str() {
            "str" => {
                params.push(format!("{arg}: &str"));
                ffi_params.push(format!("{arg}: Str"));
                values.push(format!("Str::new({arg})"));
            }
            "strs" => {
                params.push(format!("{arg}: &[impl AsRef<str>]"));
                ffi_params.push(format!("{arg}: *const Str, {arg}_len: usize"));
                writeln!(setup, "let {arg} = Str::list({arg});").unwrap();
                values.push(format!("{arg}.as_ptr(), {arg}.len()"));
            }
            node if node.starts_with('&') => {
                params.push(format!("{arg}: {node}"));
                ffi_params.push(format!("{arg}: *const NodePtr"));
                values.push(format!("{arg}.raw()"));
            }
            plain => {
                params.push(format!("{arg}: {plain}"));
                ffi_params.push(format!("{arg}: {plain}"));
                values.push(arg.clone());
            }
        }
    }
    if let Some(kind) = callback {
        let signature = match kind.as_str() {
            "event" => "&Self, &Manager",
            "update" => "f32, &Self, &Manager",
            _ => "&Self, &Manager, i32",
        };
        params.push(format!("callback: impl FnMut({signature}) + 'static"));
        ffi_params.push("callback: RawCallback".to_owned());
        values.push(format!("RawCallback::{kind}(callback)"));
    }

    let ffi = format!("beam_{class}_{name}");
    let mut call = |leading: Option<&str>, out: Option<&str>| {
        if let Some(ty) = leading {
            ffi_params.insert(0, format!("this: {ty}"));
            values.insert(0, "self.raw()".to_owned());
        }
        if let Some(ty) = out {
            ffi_params.push(format!("out: *mut {ty}"));
            values.push("out".to_owned());
        }
        writeln!(externs, "fn {ffi}({}) -> bool;", ffi_params.join(", ")).unwrap();
        format!("{ffi}({})", values.join(", "))
    };

    let (doc, signature, body) = if is_new {
        let call = call(None, Some("*mut NodePtr"));
        (
            format!("Creates a `beam::{class}`."),
            format!("new({}) -> Self", params.join(", ")),
            format!("unsafe {{ Self::from_raw(fetch(|out| {call})) }}"),
        )
    } else {
        params.insert(0, "&self".to_owned());
        let (out, result) = match ret.as_deref() {
            None => (None, ""),
            Some("String") => (Some("*mut CppString"), "take_string"),
            Some("Vec<String>") => (Some("*mut CppStrings"), "take_strings"),
            Some(plain) => (Some(plain), ""),
        };
        let call = call(Some("*const NodePtr"), out);
        let body = match out {
            None => format!("check(unsafe {{ {call} }});"),
            Some(_) => format!("unsafe {{ {result}(fetch(|out| {call})) }}"),
        };
        let ret = ret
            .as_ref()
            .map(|ret| format!(" -> {ret}"))
            .unwrap_or_default();
        let doc = if callback.is_some() {
            format!("Sets the callback of `beam::{class}::{cpp_name}`, replacing any earlier one.")
        } else {
            format!("Calls `beam::{class}::{cpp_name}`.")
        };
        (doc, format!("{name}({}){ret}", params.join(", ")), body)
    };
    let doc = if own_doc.is_empty() { &doc } else { own_doc };
    writeln!(
        types,
        "#[doc = {doc:?}]\n#[track_caller]\n#[allow(clippy::too_many_arguments, unused_parens)]\n\
         pub fn {signature} {{\n{setup}{body}\n}}"
    )
    .unwrap();
}
