//! A scope: only its glass shows the world enlarged, the gun and everything
//! around it stay as they are.
//!
//! Run with:  cargo run --manifest-path rust/Cargo.toml --example rust_scope
//! A file name after `--` saves a picture there and closes.

use std::f32::consts::TAU;

use beam::{
    App, Camera3D, Color, Error, Manager, Mesh3D, MeshData, Node, NodeBehavior, Scene, Text,
    Vector3, View3D, gen_mesh_cube, gen_mesh_torus, upload_mesh,
};

const LENS: Vector3 = Vector3::new(0.0, -0.12, -0.6);
const RADIUS: f32 = 0.09;

/// A round piece of glass facing the eye, with the picture's bottom at v = 0.
fn lens(manager: &Manager) -> Result<Mesh3D, Error> {
    const SIDES: u16 = 32;
    let mut vertices = vec![0.0, 0.0, 0.0];
    let mut texcoords = vec![0.5, 0.5];
    let mut indices = Vec::new();
    for i in 0..SIDES {
        let (sin, cos) = (TAU * f32::from(i) / f32::from(SIDES)).sin_cos();
        vertices.extend([cos * RADIUS, sin * RADIUS, 0.0]);
        texcoords.extend([0.5 + 0.5 * cos, 0.5 + 0.5 * sin]);
        indices.extend([0, 1 + i, 1 + (i + 1) % SIDES]);
    }
    let mesh = upload_mesh(&MeshData {
        vertices: &vertices,
        indices: Some(&indices),
        texcoords: Some(&texcoords),
        ..Default::default()
    })?;
    Ok(Mesh3D::new(manager, "lens", "lens", mesh, LENS))
}

/// Sways what is held, saves the picture and draws nothing.
struct Sway {
    gun: Vec<(Mesh3D, Vector3)>,
    time: f32,
    frames: u32,
    shot: Option<String>,
}

impl NodeBehavior for Sway {
    fn update(&mut self, _: &Node, delta: f32, manager: &Manager) {
        self.time += delta;
        self.frames += 1;
        let (x, y) = (
            (self.time * 1.3).sin() * 0.01,
            (self.time * 2.1).sin() * 0.006,
        );
        for (part, at) in &self.gun {
            part.set_position(Vector3::new(at.x + x, at.y + y, at.z));
        }
        if let Some(path) = &self.shot {
            if self.frames == 30 {
                manager.save_screenshot(path);
            } else if self.frames > 30 {
                manager.close();
            }
        }
    }
}

fn main() -> Result<(), Error> {
    let app = App::new("beam scope", 1280, 720, 60)?;
    let manager = app.get_manager();
    // Text in 240 lines, the world behind it in 480.
    manager.set_virtual_size(0, 240);
    manager.set_fine_height(480);
    manager.set_background_color(Color::rgb(140, 170, 200));

    let eye = Vector3::new(0.0, 1.7, 0.0);
    let ahead = Vector3::new(0.0, 1.7, -1.0);
    let world = Camera3D::new("world", eye, ahead);
    world.set_fine(true);
    let block = |name: &str, key: &str, size: [f32; 3], at, color| -> Result<Mesh3D, Error> {
        let [x, y, z] = size;
        let mesh = Mesh3D::new(&manager, name, key, gen_mesh_cube(x, y, z)?, at);
        mesh.set_tint(color);
        Ok(mesh)
    };
    let ground = Vector3::new(0.0, -0.5, -40.0);
    world.add(&block(
        "ground",
        "ground",
        [80.0, 1.0, 90.0],
        ground,
        Color::rgb(90, 110, 70),
    )?);
    for row in 0..12 {
        for column in -6..=6 {
            let tall = 0.6 + ((row * 7 + column * 3) as i32).rem_euclid(5) as f32 * 0.4;
            let at = Vector3::new(
                column as f32 * 4.0 + 2.0,
                tall / 2.0,
                -8.0 - row as f32 * 6.0,
            );
            let color = Color::rgb(80 + (row * 14) as u8, 90, 130);
            let name = format!("block {row} {column}");
            world.add(&block(
                &name,
                &format!("block {tall}"),
                [1.0, tall, 1.0],
                at,
                color,
            )?);
        }
    }
    // A target far off, to be read through the glass.
    for (i, size) in [1.2, 0.8, 0.4].into_iter().enumerate() {
        let at = Vector3::new(0.0, 1.45, -30.0 + i as f32 * 0.1);
        let color = if i == 1 {
            Color::rgb(240, 240, 240)
        } else {
            Color::rgb(210, 40, 40)
        };
        world.add(&block(
            &format!("ring {i}"),
            &format!("ring {i}"),
            [size, size, 0.05],
            at,
            color,
        )?);
    }

    // As many pixels as the glass covers in the fine picture.
    let view = View3D::new("glass", eye, Vector3::new(0.0, 1.45, -30.0), 128, 128);
    view.set_fovy(4.0);
    view.show(&world);

    let hands = Camera3D::new("hands", Vector3::default(), Vector3::new(0.0, 0.0, -1.0));
    hands.set_fovy(60.0);
    hands.set_clear_depth(true);
    hands.set_fine(true);
    let glass = lens(&manager)?;
    glass.set_view(&view);
    let ring = Mesh3D::new(
        &manager,
        "ring",
        "ring",
        gen_mesh_torus(0.1, 0.2, 8, 32)?,
        LENS,
    );
    ring.set_scale(Vector3::new(0.91, 0.91, 0.91));
    ring.set_tint(Color::rgb(25, 25, 28));
    let dark = Color::rgb(45, 45, 50);
    let dot = Vector3::new(LENS.x, LENS.y, LENS.z + 0.001);
    let dot = block(
        "dot",
        "dot",
        [0.004, 0.004, 0.001],
        dot,
        Color::rgb(255, 60, 40),
    )?;
    let base = Vector3::new(0.0, -0.23, -0.6);
    let mount = block("mount", "mount", [0.05, 0.03, 0.1], base, dark)?;
    let barrel = Vector3::new(0.0, -0.3, -0.75);
    let barrel = block("barrel", "barrel", [0.08, 0.1, 0.7], barrel, dark)?;
    let mut gun = Vec::new();
    for part in [glass, ring, dot, mount, barrel] {
        hands.add(&part);
        let at = part.get_position();
        gun.push((part, at));
    }

    let scene = Scene::new("range");
    scene.add(&world);
    scene.add(&view); // before the camera that holds its lens
    scene.add(&hands);
    let hint = Text::new("only the glass enlarges", 8.0, 6.0);
    hint.set_font_size(10.0);
    hint.set_color(Color::rgb(20, 20, 30));
    scene.add(&hint);
    app.get_scene_manager().add(&scene);
    app.get_scene_manager().switch_to_scene("range", &manager);
    let sway = Sway {
        gun,
        time: 0.0,
        frames: 0,
        shot: std::env::args().nth(1),
    };
    app.get_event().add(&Node::with_behavior("sway", sway));
    app.init();
    app.run();
    Ok(())
}
