import app.f3d.F3D.*;

public class TestImageClipboard {

  public static void main(String[] args) {
    Engine.autoloadPlugins();

    Engine engine = Engine.create(true);
    Image img = engine.getWindow().renderToImage();
    img.toClipboard();
    Image fromClipboard = Image.fromClipboard();
    if (!img.equals(fromClipboard)) {
      throw new RuntimeException("Clipboard image does not match the rendered image");
    }
    fromClipboard.delete();
    img.delete();
    engine.close();
  }
}
