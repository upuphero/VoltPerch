import AppKit

// The same original 64-unit battery and bolt as assets/voltperch.svg.
for size in [16,32,128,256,512] {
    for scale in [1,2] {
        let px = size * scale
        let image = NSBitmapImageRep(bitmapDataPlanes: nil, pixelsWide: px, pixelsHigh: px,
            bitsPerSample: 8, samplesPerPixel: 4, hasAlpha: true, isPlanar: false,
            colorSpaceName: .deviceRGB, bytesPerRow: 0, bitsPerPixel: 0)!
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = NSGraphicsContext(bitmapImageRep: image)
        let ctx = NSGraphicsContext.current!.cgContext
        ctx.scaleBy(x: CGFloat(px)/64, y: -CGFloat(px)/64)
        ctx.translateBy(x: 0, y: -64)
        NSColor(srgbRed: 0.96, green: 0.98, blue: 1, alpha: 1).setFill()
        NSBezierPath(roundedRect: CGRect(x: 5,y: 5,width: 54,height: 54), xRadius: 12, yRadius: 12).fill()
        ctx.translateBy(x: 11.2, y: 11.2)
        ctx.scaleBy(x: 0.65, y: 0.65)
        NSColor(srgbRed: 37/255, green: 99/255, blue: 235/255, alpha: 1).setFill()
        NSBezierPath(roundedRect: CGRect(x: 23,y: 2,width: 18,height: 9), xRadius: 3, yRadius: 3).fill()
        NSBezierPath(roundedRect: CGRect(x: 10,y: 9,width: 44,height: 53), xRadius: 11, yRadius: 11).fill()
        let bolt = NSBezierPath()
        bolt.move(to: CGPoint(x: 35,y: 14))
        for (x,y) in [(18,39),(30,39),(26,57),(47,29),(34,29),(40,14)] {
            bolt.line(to: CGPoint(x: x, y: y))
        }
        bolt.close()
        NSColor.white.setFill()
        bolt.fill()
        NSGraphicsContext.restoreGraphicsState()
        let suffix = scale == 2 ? "@2x" : ""
        let file = "build/mac/VoltPerch.iconset/icon_\(size)x\(size)\(suffix).png"
        try image.representation(using: .png, properties: [:])!.write(to: URL(fileURLWithPath: file))
    }
}
