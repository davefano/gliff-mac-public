import AppKit
let size = NSSize(width: 640, height: 320)
func draw(_ scale: Int) throws {
    let rep = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: 640*scale, pixelsHigh: 320*scale, bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false, colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
    rep.size = size
    NSGraphicsContext.saveGraphicsState()
    NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: rep)
    NSColor(red:0.97,green:0.95,blue:0.92,alpha:1).setFill()
    NSRect(origin:.zero,size:size).fill()
    let ink = NSColor(red:0.055,green:0.055,blue:0.055,alpha:1)
    let text = NSAttributedString(string:"Drag Gliff Mac to Applications", attributes:[.font:NSFont.systemFont(ofSize:22,weight:.semibold),.foregroundColor:ink])
    text.draw(at:NSPoint(x:(640-text.size().width)/2,y:252))
    let arrow=NSBezierPath(); arrow.lineWidth=5; arrow.lineCapStyle = .round; arrow.lineJoinStyle = .round
    arrow.move(to:NSPoint(x:285,y:162)); arrow.line(to:NSPoint(x:355,y:162)); arrow.move(to:NSPoint(x:339,y:178)); arrow.line(to:NSPoint(x:355,y:162)); arrow.line(to:NSPoint(x:339,y:146)); NSColor(red:0.93,green:0.14,blue:0.24,alpha:1).setStroke(); arrow.stroke()
    NSGraphicsContext.restoreGraphicsState()
    try rep.representation(using:.png,properties:[:])!.write(to:URL(fileURLWithPath:scale==1 ? ".build/install.png" : ".build/install@2x.png"))
}
try draw(1); try draw(2)
