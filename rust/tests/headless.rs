//! What works without a window.

use beam::*;

#[test]
fn values_round_trip() {
    let button = Button::new(
        "ok",
        20.0,
        1.0,
        Vector2::new(1.0, 2.0),
        Vector2::new(30.0, 40.0),
        Padding::new(1, 2, 3, 4),
        Color::rgb(1, 2, 3),
        Color::rgb(4, 5, 6),
        Color::rgb(7, 8, 9),
        Color::rgb(10, 11, 12),
    );
    assert_eq!(button.get_padding(), Padding::new(1, 2, 3, 4));
    // Padding is left + right wide and top + bottom high.
    assert_eq!(button.get_bounds(), Rectangle::new(1.0, 2.0, 36.0, 44.0));

    let text = Text::new("héllo", 0.0, 0.0);
    assert_eq!(text.get_text(), "héllo");
    text.set_text("");
    assert_eq!(text.get_text(), "");
    text.set_color(Color::new(1, 2, 3, 4));
    assert_eq!(text.get_color(), Color::new(1, 2, 3, 4));

    let list = ListView::new(&["a", "", "c"], Vector2::default(), Vector2::default());
    assert_eq!(list.get_items(), ["a", "", "c"]);
    assert_eq!(list.get_active(), -1);
    list.set_items(&[] as &[&str]);
    assert!(list.get_items().is_empty());
}

#[test]
fn transforms_follow_parents() {
    let parent = Object3D::new("parent", Vector3::new(1.0, 2.0, 3.0));
    let cube = Cube3D::new(
        "cube",
        Vector3::new(10.0, 0.0, 0.0),
        Vector3::new(2.0, 2.0, 2.0),
    );
    cube.set_parent(&parent);
    assert_eq!(cube.get_world_position(), Vector3::new(11.0, 2.0, 3.0));
    // Column-major: the translation is in the last four.
    assert_eq!(
        cube.get_world_matrix().values()[12..],
        [11.0, 2.0, 3.0, 1.0]
    );
    assert_eq!(cube.get_bounding_box().min, Vector3::new(10.0, 1.0, 2.0));

    let hit = cube.check_ray_collision(Ray {
        position: Vector3::new(11.0, 2.0, 10.0),
        direction: Vector3::new(0.0, 0.0, -1.0),
    });
    assert!(hit.hit);
    assert_eq!(hit.distance, 6.0);
    assert_eq!(hit.normal, Vector3::new(0.0, 0.0, 1.0));

    drop(parent);
    assert!(cube.get_parent().is_none());
}

#[test]
fn handles_share_a_node() {
    let camera = Camera3D::new("camera", Vector3::default(), Vector3::new(0.0, 0.0, 1.0));
    let cube = Cube3D::new("cube", Vector3::default(), Vector3::default());
    camera.add(&cube);
    assert_eq!(camera.child_count(), 1);

    let parent = cube.get_parent().unwrap();
    assert_eq!(&parent, camera.as_ref() as &Node);
    assert!(parent.downcast::<Camera3D>().is_some());
    assert!(parent.downcast::<Camera2D>().is_none());

    assert!(camera.remove(&cube));
    assert!(!camera.remove(&cube));
    assert_eq!(camera.child_count(), 0);
    assert!(cube.get_parent().is_none());
}

#[test]
fn tile_maps_call_their_randomizer() {
    let map = TileMap::new(
        "map",
        &[[1, 2, 3], [4, 5, 6]],
        8,
        8,
        Color::rgb(255, 255, 255),
    );
    assert_eq!(map.get_tile_at(2, 1), 6);
    assert_eq!(map.get_tile_at(3, 0), -1);

    let mut calls = 0;
    map.set_randomizer_function(move |x, y, world_x, _| {
        calls += 1;
        assert_eq!(world_x, x as f32 * 8.0);
        calls * 100 + x * 10 + y
    });
    map.generate_tiles();
    assert_eq!(map.get_tile_at(0, 0), 100);
    assert_eq!(map.get_tile_at(2, 1), 621);

    map.set_randomizer_function(|_, _, _, _| panic!("no tile"));
    let panic = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| map.generate_tiles()));
    assert_eq!(*panic.unwrap_err().downcast::<&str>().unwrap(), "no tile");
}

#[test]
#[should_panic(expected = "same length")]
fn tile_maps_are_rectangular() {
    let rows: [&[i32]; 2] = [&[1, 2], &[3]];
    TileMap::new("map", &rows, 8, 8, Color::default());
}

#[test]
fn mistakes_are_errors() {
    let failure = |data: MeshData| upload_mesh(&data).unwrap_err().to_string();
    let vertices = &[0.0; 9];
    assert!(failure(MeshData::default()).contains("at least one vertex"));
    assert!(
        failure(MeshData {
            vertices,
            indices: Some(&[0, 1, 3]),
            ..Default::default()
        })
        .contains("index 3 is past")
    );
    assert!(
        failure(MeshData {
            vertices,
            normals: Some(&[0.0; 6]),
            ..Default::default()
        })
        .contains("normals must hold 9")
    );
    assert!(
        failure(MeshData {
            vertices: &[0.0; 6],
            ..Default::default()
        })
        .contains("multiple of 3")
    );
    // All is well with this one but for the window.
    assert!(
        failure(MeshData {
            vertices,
            ..Default::default()
        })
        .contains("open window")
    );

    assert!(
        load_image("no/such/file.png")
            .unwrap_err()
            .to_string()
            .contains("no such file")
    );
    assert!(
        load_texture("x.png")
            .unwrap_err()
            .to_string()
            .contains("open window")
    );
}

#[test]
fn a_websocket_can_be_dropped_unused() {
    let client = WebSocketClient::new();
    client.set_message_handler(|_| {});
    assert!(!client.is_connected());
    assert!(client.connect("not a uri").is_err());
}
