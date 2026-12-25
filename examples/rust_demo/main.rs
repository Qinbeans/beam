//! Minimal beam demo driven from Rust, the counterpart of python_demo.
//!
//! Build a scene, register it with the App's SceneManager, then hand control to
//! the engine's game loop, which calls back into the scene's behavior.
//!
//! Run with:  cargo run --manifest-path rust/Cargo.toml --example rust_demo

use beam::{
    App, CheckBox, Color, Error, Frame, Manager, Rectangle, Scene, SceneBehavior, Text, Vector2,
};

const MAX_FRAMES: u32 = 120;
const KEY_ESCAPE: i32 = 256;

/// Counts frames and closes the app after `MAX_FRAMES`.
struct Counter {
    frames: u32,
    label: Text,
}

impl SceneBehavior for Counter {
    fn on_enter(&mut self, _scene: &Scene, manager: &Manager) {
        manager.set_background_color(Color::rgb(30, 30, 40));
    }

    fn update(&mut self, scene: &Scene, delta: f32, manager: &Manager) {
        scene.update_children(delta, manager);
        self.frames += 1;
        self.label.set_text(&format!("frame {}", self.frames));
        if self.frames >= MAX_FRAMES || manager.is_key_pressed(KEY_ESCAPE) {
            println!("closing after {} frames", self.frames);
            manager.close();
        }
    }
}

fn main() -> Result<(), Error> {
    let app = App::new("beam rust demo", 640, 360, 60)?;

    let label = Text::new("Hello from Rust", 20.0, 100.0);
    label.set_color(Color::rgb(240, 240, 240));

    let checkbox = CheckBox::new(
        "Enable",
        Vector2::new(20.0, 140.0),
        Vector2::new(20.0, 20.0),
    );
    checkbox.on_change(|checkbox, _| println!("checked: {}", checkbox.is_checked()));
    let panel = Frame::new(
        "options",
        Vector2::new(0.0, 0.0),
        Rectangle::new(10.0, 120.0, 160.0, 60.0),
    );
    panel.set_background_color(Color::new(30, 30, 40, 200));
    panel.add(&checkbox);

    let scene = Scene::with_behavior(
        "counter",
        Counter {
            frames: 0,
            label: label.clone(),
        },
    );
    scene.add(&label).add(&panel);

    let scenes = app.get_scene_manager();
    scenes.add(&scene);
    scenes.switch_to_scene("counter", &app.get_manager());

    app.init();
    app.run();
    Ok(())
}
