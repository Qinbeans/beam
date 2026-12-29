//! What needs a window, and so a display:
//!
//!     cargo test --test window -- --ignored
//!
//! There can be one window per process and GLFW wants one thread for it, so
//! these run as parts of a single test.

use std::cell::{Cell, RefCell};
use std::panic::{AssertUnwindSafe, catch_unwind};
use std::rc::Rc;
use std::time::{Duration, Instant};

use beam::*;

type Log = Rc<RefCell<Vec<String>>>;

fn open() -> App {
    App::new("beam test", 160, 120, 0).unwrap()
}

/// Runs `app` with a scene holding the given children, closing it after `frames`.
fn play(app: &App, frames: u32, scene: Scene) {
    let mut left = frames;
    let closer = Node::with_behavior(
        "closer",
        OnUpdate(move |manager: &Manager| {
            left -= 1;
            if left == 0 {
                manager.close();
            }
        }),
    );
    app.get_event().add(&closer);
    let name = scene.get_name();
    app.get_scene_manager().add(&scene);
    assert!(
        app.get_scene_manager()
            .switch_to_scene(&name, &app.get_manager())
    );
    app.init();
    app.run();
}

struct OnUpdate<F>(F);
impl<F: FnMut(&Manager) + 'static> NodeBehavior for OnUpdate<F> {
    fn update(&mut self, _: &Node, _: f32, manager: &Manager) {
        (self.0)(manager)
    }
}

/// Counts how many of itself have been dropped.
struct Dropped(Rc<Cell<u32>>);
impl Drop for Dropped {
    fn drop(&mut self) {
        self.0.set(self.0.get() + 1);
    }
}

#[test]
#[ignore = "opens windows"]
fn window() {
    only_one_app();
    scenes_switch_between_frames();
    children_can_change_during_the_walk();
    cycles_are_freed();
    panics_come_out_of_run();
    release_waits_for_the_walk();
    meshes_and_shaders();
    textures_and_depth();
    virtual_size();
    fine_picture();
    second_view();
    mouse_and_window();
    frame_limit();
    screens();
    graphics_card();
    assets();
    audio();
    nodes_can_outlive_the_window();
}

fn only_one_app() {
    let app = open();
    assert!(App::new("second", 10, 10, 0).is_err());
    std::thread::spawn(|| assert!(gen_mesh_cube(1.0, 1.0, 1.0).is_err()))
        .join()
        .unwrap();
    drop(app);
}

fn frame_limit() {
    let app = open();
    let mut frame = 0;
    let mut since = Instant::now();
    let times = Rc::new(RefCell::new(Vec::new()));
    let taken = times.clone();
    app.get_event().add(&Node::with_behavior(
        "limits",
        OnUpdate(move |manager: &Manager| {
            match frame {
                0 => manager.set_target_fps(20),
                // The first frame under a new limit is left out.
                2 | 14 => since = Instant::now(),
                12 => {
                    taken.borrow_mut().push(since.elapsed());
                    manager.set_target_fps(0);
                }
                24 => taken.borrow_mut().push(since.elapsed()),
                _ => {}
            }
            frame += 1;
        }),
    ));
    play(&app, 25, Scene::new("scene"));

    let times = times.borrow();
    assert!(times[0] >= Duration::from_millis(450), "{times:?}");
    assert!(times[1] < times[0], "{times:?}");
}

/// Set `BEAM_TEST_SCREENS` to check where windows go: the monitors' sizes in
/// their order, then the one the mouse is on, as `1280x720,1024x600:1`. Without
/// it, this only goes through the calls.
fn screens() {
    let expected = std::env::var("BEAM_TEST_SCREENS").ok().map(|text| {
        let (sizes, pointer) = text.split_once(':').unwrap();
        let sizes: Vec<(i32, i32)> = sizes
            .split(',')
            .map(|size| {
                let (width, height) = size.split_once('x').unwrap();
                (width.parse().unwrap(), height.parse().unwrap())
            })
            .collect();
        (sizes, pointer.parse::<usize>().unwrap())
    });
    let is_on = |seen: (i32, i32), monitor: usize| {
        if let Some((sizes, _)) = &expected {
            assert_eq!(seen, sizes[monitor], "not on monitor {monitor}");
        }
    };
    let pointer = expected.as_ref().map_or(0, |(_, pointer)| *pointer);

    // Chosen right after opening, before borderless.
    // Some(0) last: it takes the focus to that monitor with it.
    for chosen in [None, Some(usize::MAX), Some(0)] {
        let app = open();
        let manager = app.get_manager();
        assert!(!manager.monitor_names().is_empty());
        manager.set_monitor(chosen);
        manager.set_borderless(true);
        let size = steps(
            &app,
            vec![
                Box::new(|m| {
                    assert!(m.is_borderless());
                }),
                Box::new(|m| m.set_borderless(false)),
            ],
        );
        is_on(
            size[0],
            chosen.filter(|&m| m != usize::MAX).unwrap_or(pointer),
        );
    }

    // Moved and switched while running.
    let app = open();
    let manager = app.get_manager();
    let last = manager.monitor_names().len() - 1;
    let sizes = steps(
        &app,
        vec![
            Box::new(|m| m.set_borderless(true)),
            Box::new(|m| m.set_monitor(Some(0))),
            Box::new(move |m| m.set_monitor(Some(last))),
            Box::new(|m| m.set_monitor(Some(0))),
            Box::new(|m| {
                assert!(m.is_borderless());
                m.set_borderless(false);
            }),
            Box::new(|m| {
                assert!(!m.is_borderless());
                m.set_fullscreen(true);
            }),
            Box::new(move |m| {
                assert!(m.is_fullscreen());
                m.set_monitor(Some(last));
            }),
            Box::new(|m| m.set_fullscreen(false)),
            Box::new(|m| {
                assert!(!m.is_fullscreen());
                m.set_monitor(None);
                m.set_borderless(true);
            }),
            // raylib remembers this beyond the window.
            Box::new(|m| m.set_borderless(false)),
        ],
    );
    is_on(sizes[1], 0);
    is_on(sizes[2], last);
    is_on(sizes[3], 0);
    is_on(sizes[5], 0);
    is_on(sizes[6], last);
    is_on(sizes[8], pointer);
}

type Step = Box<dyn Fn(&Manager)>;

/// Runs `app` once through `steps`, giving the window system time after each to
/// have its say, and returns the size of the window after each.
fn steps(app: &App, steps: Vec<Step>) -> Vec<(i32, i32)> {
    const FRAMES: usize = 30;
    let sizes = Rc::new(RefCell::new(Vec::new()));
    let seen = sizes.clone();
    let mut frame = 0;
    app.get_event().add(&Node::with_behavior(
        "steps",
        OnUpdate(move |manager: &Manager| {
            if frame == 0 {
                manager.set_target_fps(100);
            }
            if frame > 0 && frame % FRAMES == 0 {
                seen.borrow_mut()
                    .push((manager.get_screen_width(), manager.get_screen_height()));
            }
            match steps.get(frame / FRAMES) {
                Some(step) if frame % FRAMES == 0 => step(manager),
                None => manager.close(),
                _ => {}
            }
            frame += 1;
        }),
    ));
    app.init();
    app.run();
    sizes.take()
}

fn scenes_switch_between_frames() {
    struct Logged {
        log: Log,
        scenes: SceneManager,
        next: &'static str,
    }
    impl SceneBehavior for Logged {
        fn update(&mut self, scene: &Scene, _: f32, manager: &Manager) {
            self.log
                .borrow_mut()
                .push(format!("update {}", scene.get_name()));
            // The scene is borrowed here, and on_exit needs it too.
            assert!(self.scenes.switch_to_scene(self.next, manager));
            assert!(!self.scenes.switch_to_scene("nowhere", manager));
            self.log.borrow_mut().push("still here".into());
        }
        fn on_enter(&mut self, scene: &Scene, _: &Manager) {
            self.log
                .borrow_mut()
                .push(format!("enter {}", scene.get_name()));
        }
        fn on_exit(&mut self, scene: &Scene, _: &Manager) {
            self.log
                .borrow_mut()
                .push(format!("exit {}", scene.get_name()));
        }
    }

    let app = open();
    let log = Log::default();
    let scenes = app.get_scene_manager();
    let make = |name, next| {
        Scene::with_behavior(
            name,
            Logged {
                log: log.clone(),
                scenes: scenes.clone(),
                next,
            },
        )
    };
    scenes.add(&make("b", "a"));
    play(&app, 2, make("a", "b"));
    assert_eq!(
        *log.borrow(),
        [
            "enter a",
            "update a",
            "still here",
            "exit a",
            "enter b", //
            "update b",
            "still here",
            "exit b",
            "enter a",
        ]
    );
}

fn children_can_change_during_the_walk() {
    let app = open();
    let scene = Scene::new("scene");
    let camera = Camera3D::new("camera", Vector3::new(0.0, 0.0, 5.0), Vector3::default());
    scene.add(&camera);

    let updates = Rc::new(Cell::new(0));
    for i in 0..4 {
        // Each spawns more into the containers being walked, enough to make
        // them reallocate, and removes itself, the only owner being the camera.
        let cube = Cube3D::new("spawner", Vector3::default(), Vector3::new(1.0, 1.0, 1.0));
        camera.add(&cube);
        let (scene, camera, updates) = (scene.clone(), camera.clone(), updates.clone());
        cube.on_update(move |_, cube, _| {
            for _ in 0..50 {
                let spawned = Cube3D::new("spawned", Vector3::default(), Vector3::default());
                let updates = updates.clone();
                spawned.on_update(move |_, _, _| updates.set(updates.get() + 1));
                camera.add(&spawned);
                scene.add(&Text::new("spawned", 0.0, 0.0));
            }
            // Replacing the running callback must not pull it from under us.
            cube.on_update(|_, _, _| {});
            assert!(camera.remove(cube), "cube {i}");
        });
    }
    let count = Rc::new(Cell::new(0));
    let (seen, watched) = (count.clone(), camera.clone());
    camera.on_draw(move |_, _| seen.set(watched.child_count()));
    play(&app, 3, scene);
    assert_eq!(count.get(), 200);
    assert_eq!(updates.get(), 400); // in the second and third frame
}

fn cycles_are_freed() {
    let app = open();
    let drops = Rc::new(Cell::new(0));
    let scene = Scene::new("scene");
    let text = Text::new("text", 0.0, 0.0);
    let frame = Frame::new("frame", Vector2::default(), Rectangle::default());
    let (cycle, guard) = ((scene.clone(), frame.clone()), Dropped(drops.clone()));
    frame.on_update(move |_, _, _| {
        let _ = (&cycle, &guard);
    });
    frame.add(&text);
    scene.add(&frame);
    drop((text, frame));
    play(&app, 1, scene);
    assert_eq!(drops.get(), 1);
}

fn panics_come_out_of_run() {
    let app = open();
    let scene = Scene::new("scene");
    let frame = Frame::new("frame", Vector2::default(), Rectangle::default());
    frame.on_draw(|_, _| panic!("on purpose"));
    scene.add(&frame);
    let panic = catch_unwind(AssertUnwindSafe(|| play(&app, 5, scene))).unwrap_err();
    assert_eq!(*panic.downcast::<&str>().unwrap(), "on purpose");
    // Nothing is stuck.
    frame.on_draw(|_, manager| manager.close());
    app.run();
}

fn release_waits_for_the_walk() {
    let app = Rc::new(open());
    let calls = Rc::new(Cell::new(0));
    let (inner, seen) = (Rc::downgrade(&app), calls.clone());
    let nested = OnUpdate(move |_: &Manager| {
        seen.set(seen.get() + 1);
        inner.upgrade().unwrap().release();
    });
    app.get_event()
        .add(&Node::with_behavior("nested", nested))
        .add(&Text::new("", 0.0, 0.0));
    // Stepped by hand, a release is put off; in run() it is refused.
    for _ in 0..2 {
        app.get_event().update(0.0, &app.get_manager());
    }
    assert_eq!(calls.get(), 1);

    let inner = Rc::downgrade(&app);
    let nested = OnUpdate(move |_: &Manager| inner.upgrade().unwrap().release());
    app.get_event().add(&Node::with_behavior("nested", nested));
    assert!(catch_unwind(AssertUnwindSafe(|| app.run())).is_err());
}

fn meshes_and_shaders() {
    let app = open();
    let manager = app.get_manager();
    let quad = |z: f32| {
        upload_mesh(&MeshData {
            vertices: &[-1.0, -1.0, z, 1.0, -1.0, z, 1.0, 1.0, z, -1.0, 1.0, z],
            indices: Some(&[0, 1, 2, 0, 2, 3]),
            normals: Some(&[0.0; 12]),
            texcoords: Some(&[0.0; 8]),
            colors: Some(&[255; 16]),
            dynamic: false,
        })
        .unwrap()
    };
    assert_eq!(
        (quad(0.0).vertex_count(), quad(0.0).triangle_count()),
        (4, 2)
    );
    assert!(gen_mesh_plane(1.0, 1.0, 0, 1).is_err());
    for mesh in [
        gen_mesh_sphere(1.0, 8, 8),
        gen_mesh_cylinder(1.0, 1.0, 8),
        gen_mesh_cone(1.0, 1.0, 8),
        gen_mesh_torus(0.5, 1.0, 8, 8),
        gen_mesh_plane(1.0, 1.0, 2, 2),
    ] {
        assert!(mesh.unwrap().vertex_count() > 0);
    }

    let node = Mesh3D::new(&manager, "a", "quad", quad(0.0), Vector3::default());
    let other = Mesh3D::new(&manager, "b", "quad", quad(0.0), Vector3::default());
    assert!(node.set_mesh(&manager, "quad", quad(1.0)).is_err());
    drop(other);
    node.set_mesh(&manager, "quad", quad(1.0)).unwrap();
    assert_eq!(node.get_bounding_box().max.z, 1.0);
    node.set_mesh(&manager, "second", quad(2.0)).unwrap();
    for (key, z) in [("quad", 1.0), ("second", 2.0), ("quad", 1.0)] {
        node.use_mesh(&manager, key).unwrap();
        assert_eq!(node.get_bounding_box().max.z, z);
    }
    assert!(node.use_mesh(&manager, "none").is_err());
    node.set_mesh(&manager, "quad", quad(0.0)).unwrap();

    assert!(load_shader_from_memory(None, Some("not glsl")).is_err());
    let shader = load_shader_from_memory(
        None,
        Some("#version 330\nuniform vec4 paint; out vec4 color; void main() { color = paint; }"),
    )
    .unwrap();
    let paint = shader.get_location("paint");
    assert!(paint >= 0);
    shader.set_vec4(paint, 0.0, 1.0, 0.0, 1.0);
    node.set_shader(&shader);
    drop(shader); // the node keeps it

    let camera = Camera3D::new("camera", Vector3::new(0.0, 0.0, 1.0), Vector3::default());
    camera.add(&node);
    let shot = Rc::new(RefCell::new(None));
    let seen = shot.clone();
    camera.on_draw(move |_, _| *seen.borrow_mut() = Some(load_image_from_screen().unwrap()));
    let scene = Scene::new("scene");
    scene.add(&camera);
    play(&app, 2, scene);

    let image = shot.take().unwrap();
    let pixels = image.pixels().unwrap();
    let (width, height) = (image.width() as usize, image.height() as usize);
    assert_eq!(pixels.len(), width * height * 4);
    let middle = (height / 2 * width + width / 2) * 4;
    assert_eq!(pixels[middle..middle + 4], [0, 255, 0, 255]);
}

/// A square in the plane z = 0 facing the camera, with texcoords.
fn square() -> Mesh {
    upload_mesh(&MeshData {
        vertices: &[-1., -1., 0., 1., -1., 0., 1., 1., 0., -1., 1., 0.],
        indices: Some(&[0, 1, 2, 0, 2, 3]),
        normals: None,
        texcoords: Some(&[0., 1., 1., 1., 1., 0., 0., 0.]),
        colors: None,
        dynamic: false,
    })
    .unwrap()
}

fn pixel(image: &Image, x: i32, y: i32) -> [u8; 3] {
    let start = ((y * image.width() + x) * 4) as usize;
    image.pixels().unwrap()[start..start + 3]
        .try_into()
        .unwrap()
}

/// A view of its own, into a lens on a mesh and flat on the screen.
fn second_view() {
    let app = open();
    let manager = app.get_manager();
    manager.set_virtual_size(160, 120);
    manager.set_background_color(Color::new(0, 0, 255, 255));

    let eye = Vector3::new(0.0, 0.0, 5.0);
    let drawn = |mesh: &Mesh3D| {
        let count = Rc::new(Cell::new(0));
        let counted = count.clone();
        mesh.on_draw(move |_, _| counted.set(counted.get() + 1));
        count
    };
    let green = |name: &str, position| {
        let mesh = Mesh3D::new(&manager, name, "square", square(), position);
        mesh.set_tint(Color::new(0, 255, 0, 255));
        mesh
    };
    let world = Camera3D::new("world", eye, Vector3::default());
    let ahead = green("ahead", Vector3::default());
    // Far to the side of what either camera sees.
    let aside = green("aside", Vector3::new(100.0, 0.0, 0.0));
    let kept = green("kept", Vector3::new(-100.0, 0.0, 0.0));
    kept.set_cullable(false);
    let draws = [drawn(&ahead), drawn(&aside), drawn(&kept)];
    world.add(&ahead);
    world.add(&aside);
    world.add(&kept);

    // Narrow enough that the square fills its picture.
    let view = View3D::new("view", eye, Vector3::default(), 32, 32);
    view.set_fovy(10.0);
    view.show(&world);
    view.set_area(Rectangle::new(0.0, 0.0, 40.0, 40.0), 1.0);
    view.set_interval(3);
    let taken = Rc::new(Cell::new((0, 0)));
    let (begun, ended) = (taken.clone(), taken.clone());
    view.on_begin(move |_, _| begun.set((begun.get().0 + 1, begun.get().1)));
    view.on_end(move |_, _| ended.set((ended.get().0, ended.get().1 + 1)));

    let hands = Camera3D::new("hands", eye, Vector3::default());
    hands.set_clear_depth(true);
    let lens = green("lens", Vector3::new(2.0, -1.5, 0.0));
    lens.set_tint(Color::new(255, 255, 255, 255));
    lens.set_scale(Vector3::new(0.2, 0.2, 0.2));
    lens.set_view(&view);
    hands.add(&lens);

    let image = show(&app, 6, &[&world, &view, &hands]);
    // Frames 0 and 3.
    assert_eq!(taken.get(), (2, 2));
    // The world camera draws all three in every frame; the view leaves one out.
    assert_eq!(draws.map(|count| count.get()), [8, 6, 8]);
    // Beside the world's square: the lens, and the middle of the round area,
    // but not the corner outside of it.
    assert_eq!(pixel(&image, 138, 103), GREEN);
    assert_eq!(pixel(&image, 20, 20), GREEN);
    assert_eq!(pixel(&image, 1, 1), BLUE);
}

/// Adds a node that takes a picture once everything else is drawn, and keeps
/// the last. It also counts down to closing the window, which [`play`] cannot do
/// twice with one app.
fn show(app: &App, frames: u32, nodes: &[&dyn AsRef<Node>]) -> Image {
    struct Shoot(Rc<RefCell<Option<Image>>>);
    impl NodeBehavior for Shoot {
        fn draw(&mut self, _: &Node, _: &Manager) {
            *self.0.borrow_mut() = Some(load_image_from_screen().unwrap());
        }
    }
    let shot = Rc::new(RefCell::new(None));
    let scene = Scene::new("scene");
    for node in nodes {
        scene.add((*node).as_ref());
    }
    app.get_event()
        .add(&Node::with_behavior("shoot", Shoot(shot.clone())));
    play(app, frames, scene);
    shot.take().unwrap()
}

/// A picture 2 pixels wide, red on the left and blue on the right, as a file.
fn red_blue() -> String {
    let path = std::env::temp_dir().join(format!("beam-rust-{}.qoi", std::process::id()));
    let mut file = b"qoif".to_vec();
    file.extend(2u32.to_be_bytes());
    file.extend(1u32.to_be_bytes());
    file.extend([3, 0]);
    file.extend([0xfe, 255, 0, 0, 0xfe, 0, 0, 255]);
    file.extend([0, 0, 0, 0, 0, 0, 0, 1]);
    std::fs::write(&path, file).unwrap();
    path.to_str().unwrap().into()
}

const RED: [u8; 3] = [255, 0, 0];
const BLUE: [u8; 3] = [0, 0, 255];
const GREEN: [u8; 3] = [0, 255, 0];

fn textures_and_depth() {
    // Behind a wall for the world's camera, unless the second forgets the depth.
    for clear in [false, true] {
        let app = open();
        let manager = app.get_manager();
        let file = red_blue();
        manager
            .set_asset("red-blue", load_texture(&file).unwrap())
            .unwrap();
        std::fs::remove_file(file).unwrap();

        let eye = Vector3::new(0.0, 0.0, 2.0);
        let near = Vector3::new(0.0, 0.0, 1.0);
        let wall = Mesh3D::new(&manager, "wall", "square", square(), near);
        wall.set_tint(Color::new(0, 255, 0, 255));
        let held = Mesh3D::new(&manager, "held", "square", square(), Vector3::default());
        assert!(held.set_texture(&manager, "none").is_err());
        held.set_texture(&manager, "red-blue").unwrap();

        let world = Camera3D::new("world", eye, Vector3::default());
        world.add(&wall);
        let hands = Camera3D::new("hands", eye, Vector3::default());
        hands.set_clear_depth(clear);
        hands.add(&held);

        let image = show(&app, 2, &[&world, &hands]);
        let (x, y) = (image.width() / 2, image.height() / 2);
        let sides = [pixel(&image, x - 8, y), pixel(&image, x + 8, y)];
        // The wall shares its mesh and material with the textured square, and
        // still is plain green.
        assert_eq!(sides, if clear { [RED, BLUE] } else { [GREEN, GREEN] });
    }
}

fn virtual_size() {
    let app = open();
    let manager = app.get_manager();
    let window = (manager.get_screen_width(), manager.get_screen_height());

    manager.set_virtual_size(0, 60);
    let follows = (60.0 * window.0 as f32 / window.1 as f32).round() as i32;
    assert_eq!(manager.get_screen_width(), follows);
    assert_eq!(manager.get_screen_height(), 60);
    manager.set_virtual_size(0, 0);
    assert_eq!(
        (manager.get_screen_width(), manager.get_screen_height()),
        window
    );

    // A square picture leaves bars at the sides of this window.
    manager.set_virtual_size(30, 30);
    manager.set_background_color(Color::new(255, 0, 0, 255));
    let swap = load_shader_from_memory(
        None,
        Some(
            "#version 330\nin vec2 fragTexCoord; uniform sampler2D texture0; out vec4 color;\n\
             void main() { color = texture(texture0, fragTexCoord).bgra; }",
        ),
    )
    .unwrap();
    manager.set_screen_shader(&swap);
    drop(swap); // the engine keeps it

    let camera = Camera3D::new("camera", Vector3::new(0.0, 0.0, 5.0), Vector3::default());
    let middle = camera.world_to_screen(Vector3::default());
    assert_eq!((middle.x, middle.y), (15.0, 15.0));

    let file = std::env::temp_dir().join(format!("beam-rust-shot-{}.png", std::process::id()));
    manager.save_screenshot(file.to_str().unwrap());
    let small = show(&app, 2, &[&camera]);
    assert_eq!((small.width(), small.height()), (30, 30));
    assert_eq!(pixel(&small, 15, 15), RED);

    let full = load_image(file.to_str().unwrap()).unwrap();
    std::fs::remove_file(file).unwrap();
    assert!(full.width() > full.height());
    assert_eq!(
        pixel(&full, full.width() / 2, full.height() / 2),
        BLUE,
        "through the shader"
    );
    assert_eq!(pixel(&full, 1, full.height() / 2), [0, 0, 0], "a bar");
}

fn fine_picture() {
    // Through the engine's own way of putting the two together, and a shader's.
    // Without a camera for it, it is as if there were no fine picture.
    for (shaded, is_fine) in [(false, true), (true, true), (true, false)] {
        let app = open();
        let manager = app.get_manager();
        manager.set_virtual_size(40, 30);
        manager.set_fine_height(60);
        manager.set_background_color(Color::new(0, 0, 255, 255));
        if shaded {
            let both = load_shader_from_memory(
                None,
                Some(
                    "#version 330\nin vec2 fragTexCoord; uniform sampler2D texture0;\n\
                     uniform sampler2D fine; uniform float fineDrawn; out vec4 color;\n\
                     void main() { vec4 small = texture(texture0, fragTexCoord);\n\
                     vec3 world = texture(fine, fragTexCoord).rgb * fineDrawn;\n\
                     color = vec4(small.rgb + world * (1.0 - small.a), 1.0); }",
                ),
            )
            .unwrap();
            manager.set_screen_shader(&both);
        }

        let eye = Vector3::new(0.0, 0.0, 2.0);
        let square = Mesh3D::new(&manager, "square", "square", square(), Vector3::default());
        square.set_tint(Color::new(255, 0, 0, 255));
        let world = Camera3D::new("world", eye, Vector3::default());
        world.set_fine(is_fine);
        world.add(&square);

        // Half of what is behind it, over the left of the square and what is beside it.
        let none = Color::default();
        let half = Color::new(0, 255, 0, 128);
        let (at, size) = (Vector2::new(0.0, 0.0), Vector2::new(20.0, 30.0));
        let pad = Padding::default();
        let glass = Button::new("", 10.0, 1.0, at, size, pad, half, none, half, none);

        let file = std::env::temp_dir().join(format!("beam-rust-fine-{}.png", std::process::id()));
        manager.save_screenshot(file.to_str().unwrap());
        let image = show(&app, 2, &[&world, &glass]);
        let size = (manager.get_screen_width(), manager.get_screen_height());
        assert_eq!(size, (40, 30));
        let size = (image.width(), image.height());
        assert_eq!(size, if is_fine { (80, 60) } else { (40, 30) });
        let full = load_image(file.to_str().unwrap()).unwrap();
        std::fs::remove_file(file).unwrap();
        for seen in [&image, &full] {
            // The window can have bars at its sides.
            let at = |x: f32| {
                let high = seen.height() as f32;
                let x = seen.width() as f32 / 2.0 + (x - 0.5) * high * 4.0 / 3.0;
                pixel(seen, x as i32, seen.height() / 2)
            };
            assert_eq!(at(0.55), RED);
            assert_eq!(at(0.98), BLUE);
            let near = |seen: [u8; 3], wanted: [u8; 3]| {
                let mut both = seen.iter().zip(wanted);
                assert!(
                    both.all(|(a, b)| a.abs_diff(b) < 3),
                    "{seen:?} is not {wanted:?}"
                );
            };
            near(at(0.45), [127, 128, 0]);
            near(at(0.02), [0, 128, 127]);
        }
    }
}

fn mouse_and_window() {
    let app = open();
    let manager = app.get_manager();
    assert!(!manager.is_mouse_captured());
    manager.set_mouse_captured(true);
    assert!(manager.is_mouse_captured());
    let delta = manager.get_mouse_delta();
    assert_eq!((delta.x, delta.y), (0.0, 0.0), "the jump is swallowed");
    assert_eq!(manager.get_mouse_wheel(), 0.0);

    let before = manager.get_screen_width();
    manager.set_borderless(true);
    manager.set_borderless(true);
    assert!(manager.is_borderless() && !manager.is_fullscreen());
    play(&app, 5, Scene::new("scene"));
    assert!(manager.get_screen_width() > before);
    manager.set_fullscreen(true);
    assert!(manager.is_fullscreen() && !manager.is_borderless());
    manager.set_borderless(true);
    assert!(manager.is_borderless() && !manager.is_fullscreen());
    manager.set_borderless(false);
    assert!(!manager.is_borderless());

    drop(app);
    assert!(!manager.is_borderless());
    assert!(catch_unwind(AssertUnwindSafe(|| manager.set_mouse_captured(true))).is_err());
    // Nothing of it is left for the next window.
    let app = open();
    assert!(!app.get_manager().is_mouse_captured());
}

fn graphics_card() {
    let app = open();
    let manager = app.get_manager();
    let ask = || {
        [
            manager.get_graphics_card_name(),
            manager.get_graphics_vendor(),
            manager.get_opengl_version(),
        ]
    };
    assert!(ask().iter().all(|text| !text.is_empty()), "{:?}", ask());
    drop(app);
    assert_eq!(ask(), ["", "", ""]);
}

fn assets() {
    let app = open();
    let manager = app.get_manager();
    let path = std::env::temp_dir().join(format!("beam-rust-{}.png", std::process::id()));
    let path = path.to_str().unwrap();
    assert!(load_image_from_screen().unwrap().export(path));

    let bound = Rectangle::new(0.0, 0.0, 16.0, 16.0);
    let sprite = |bound| Sprite::new(&manager, "sprite", Vector2::default(), bound);
    assert!(
        sprite(bound)
            .unwrap_err()
            .to_string()
            .contains("textureMap")
    );
    manager
        .set_asset("textureMap", load_image(path).unwrap())
        .unwrap();
    assert!(
        manager
            .set_asset("textureMap", load_image(path).unwrap())
            .is_err()
    );
    assert!(sprite(Rectangle::new(0.0, 0.0, 1e6, 16.0)).is_err());
    let sprite = sprite(bound).unwrap();

    assert_eq!(
        manager
            .get_asset::<Texture>("spriteTexture")
            .unwrap()
            .width(),
        16
    );
    assert!(manager.get_asset::<Texture>("textureMap").is_err());
    assert!(manager.get_asset::<Image>("nothing").is_err());
    let texture = load_texture_from_image(&manager.get_asset::<Image>("textureMap").unwrap());
    assert!(texture.unwrap().width() >= 160);
    assert!(measure_text_ex("wide", 20.0, 1.0, None).unwrap().x > 10.0);

    let tiles = TileMap::generate(
        "map",
        path,
        (16, 16),
        (2, 2),
        Vector2::default(),
        |x, _, _, _| x,
        Color::default(),
    );
    assert!(tiles.get_total_tile_count() > 1);

    let scene = Scene::new("scene");
    scene.add(&sprite).add(&tiles);
    play(&app, 2, scene);
    std::fs::remove_file(path).unwrap();
}

/// A second of 440 Hz at a sample rate the device is unlikely to have.
fn write_wav(path: &std::path::Path) {
    let rate = 22050u32;
    let samples: Vec<u8> = (0..rate)
        .flat_map(|i| {
            let phase = i as f32 / rate as f32 * 440.0 * std::f32::consts::TAU;
            ((phase.sin() * 300.0) as i16).to_le_bytes()
        })
        .collect();
    let mut wav = Vec::new();
    wav.extend(b"RIFF");
    wav.extend((36 + samples.len() as u32).to_le_bytes());
    wav.extend(b"WAVEfmt ");
    wav.extend(16u32.to_le_bytes());
    wav.extend(1u16.to_le_bytes());
    wav.extend(1u16.to_le_bytes());
    wav.extend(rate.to_le_bytes());
    wav.extend((rate * 2).to_le_bytes());
    wav.extend(2u16.to_le_bytes());
    wav.extend(16u16.to_le_bytes());
    wav.extend(b"data");
    wav.extend((samples.len() as u32).to_le_bytes());
    wav.extend(samples);
    std::fs::write(path, wav).unwrap();
}

fn audio() {
    let app = open();
    let manager = app.get_manager();
    assert!(AudioSource::new(&manager, "none", "no/such.wav").is_err());

    let path = std::env::temp_dir().join(format!("beam-rust-{}.wav", std::process::id()));
    write_wav(&path);
    let file = path.to_str().unwrap();
    match load_sound(file) {
        // The first sound ever loaded has content, see requireAudio in shim.cpp.
        Ok(sound) => assert!(sound.frame_count() > 0),
        Err(error) => {
            println!("skipping audio: {error}");
            std::fs::remove_file(path).unwrap();
            return;
        }
    }
    let source = AudioSource::new(&manager, "beep", file).unwrap();
    source.set_volume(0.0);
    source.play();
    assert!(source.is_playing());
    source.stop();
    // Of its own, a node is not stopped by another one of the same file.
    let other = AudioSource::new(&manager, "other", file).unwrap();
    source.set_voices(&manager, 2).unwrap();
    assert_eq!(source.get_volume(), 0.0);
    source.play();
    source.play();
    source.play();
    other.stop();
    assert!(source.is_playing() && !other.is_playing());
    source.stop();
    assert!(!source.is_playing());
    // Placed, it plays on a voice of its own, even without being given any.
    assert_eq!((source.get_pan(), source.is_placed()), (0.0, false));
    source.set_voices(&manager, 0).unwrap();
    source.place(1.0, 0.0, 0.0);
    source.play();
    other.stop();
    assert!(source.is_playing() && source.is_placed());
    source.move_to(0.0, f32::NAN, -1.0);
    source.set_reference_distance(5.0);
    assert_eq!(source.get_reference_distance(), 5.0);
    source.unplace();
    source.play();
    assert!(source.is_playing() && !source.is_placed());
    source.place(0.0, 0.0, 0.0);
    source.play();
    let music = MusicPlayer::new(&manager, "music", file).unwrap();
    assert!((music.get_time_length() - 1.0).abs() < 0.01);

    // The nodes keep the manager, and with it the device, alive.
    drop((manager, app));
    source.play();
    assert!(source.is_playing());
    std::fs::remove_file(path).unwrap();
}

fn nodes_can_outlive_the_window() {
    let app = open();
    let manager = app.get_manager();
    let mesh = gen_mesh_cube(1.0, 1.0, 1.0).unwrap();
    let node = Mesh3D::new(&manager, "node", "cube", mesh, Vector3::default());
    let spare = gen_mesh_cube(1.0, 1.0, 1.0).unwrap();
    let shader = load_shader_from_memory(None, None).unwrap();
    let image = load_image_from_screen().unwrap();
    let path = std::env::temp_dir().join(format!("beam-rust-tile-{}.png", std::process::id()));
    assert!(image.export(path.to_str().unwrap()));
    let tiles = TileMap::new("map", &[[0]], 8, 8, Color::default());
    assert!(tiles.load_texture(path.to_str().unwrap()));
    std::fs::remove_file(path).unwrap();
    drop(app);

    assert_eq!(node.get_bounding_box().max.x, 0.5);
    assert!(catch_unwind(AssertUnwindSafe(|| node.draw(&manager))).is_err());
    assert!(catch_unwind(AssertUnwindSafe(|| shader.set_float(0, 1.0))).is_err());
    assert!(image.pixels().is_ok());

    // Nor do they disturb the next one.
    let app = open();
    assert!(app.get_manager().set_asset("old", spare).is_err());
    drop((tiles, node, shader, manager));
    drop(app);
}
