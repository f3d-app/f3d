import f3d


def test_image_clipboard():
    engine = f3d.Engine.create(True)
    img = engine.window.render_to_image()
    img.to_clipboard()
    assert img == f3d.Image.from_clipboard()
