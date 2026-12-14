package aozora.powerarmor.design {
    import flash.display.Graphics;
    import flash.display.Sprite;
    import flash.events.Event;
    import flash.filters.GlowFilter;
    import flash.utils.getTimer;

    public class TargetMarkerIcon extends Sprite {
        public static const C1:String="C-1";
        public static const C2:String="C-2";
        public static const C3:String="C-3";

        private static const GREEN:uint=0x9AC98A;
        private static const PALE_GREEN:uint=0xC4DDB0;
        private static const DARK:uint=0x182018;

        private var style:String;
        private var halo:Sprite=new Sprite();
        private var frame:Sprite=new Sprite();
        private var motion:Sprite=new Sprite();
        private var locatorLights:Array=[];
        private var phase:Number=0;
        private var lastFrame:int=0;

        public function TargetMarkerIcon(markerStyle:String) {
            style=markerStyle;
            mouseEnabled=false;
            mouseChildren=false;
            drawMarker();
            addChild(halo);
            addChild(motion);
            addChild(frame);
            addEventListener(Event.ENTER_FRAME,animate);
        }

        private function drawMarker():void {
            if(style==C1)drawSegmentedRing();
            else if(style==C2)drawPrismFrame();
            else drawScanProjection();
        }

        private function drawSegmentedRing():void {
            halo.graphics.lineStyle(1.5,GREEN,0.46);
            halo.graphics.drawCircle(0,0,43);
            halo.filters=[new GlowFilter(GREEN,0.46,9,9,1.2,1)];
            drawRingSegments(frame.graphics,37,0.18,DARK,6,1);
            drawRingSegments(frame.graphics,37,0.18,GREEN,3.2,1);
            drawRingSegments(frame.graphics,31,0.1,DARK,3.8,0.9);
            drawRingSegments(frame.graphics,31,0.1,PALE_GREEN,1.8,0.9);
            drawCenter(frame.graphics);
            motion.graphics.lineStyle(1.7,PALE_GREEN,0.95);
            for(var i:int=0;i<4;i++) {
                var angle:Number=i*Math.PI/2+0.35;
                motion.graphics.beginFill(PALE_GREEN,0.95);
                motion.graphics.drawCircle(Math.cos(angle)*41,Math.sin(angle)*41,2.1);
                motion.graphics.endFill();
            }
            motion.filters=[new GlowFilter(GREEN,0.58,5,5,1.1,1)];
        }

        private function drawPrismFrame():void {
            halo.graphics.lineStyle(1.2,GREEN,0.25);
            halo.graphics.drawRoundRect(-43,-43,86,86,18,18);
            halo.filters=[new GlowFilter(GREEN,0.38,8,8,1.0,1)];
            frame.graphics.lineStyle(6,DARK,1);
            drawRoundedCorners(frame.graphics,35,10);
            frame.graphics.lineStyle(3,GREEN,1);
            drawRoundedCorners(frame.graphics,35,10);
            frame.graphics.lineStyle(1.1,PALE_GREEN,0.78);
            frame.graphics.moveTo(-7,0);frame.graphics.lineTo(-2.4,0);
            frame.graphics.moveTo(2.4,0);frame.graphics.lineTo(7,0);
            frame.graphics.moveTo(0,-7);frame.graphics.lineTo(0,-2.4);
            frame.graphics.moveTo(0,2.4);frame.graphics.lineTo(0,7);
            frame.graphics.beginFill(PALE_GREEN,0.92);frame.graphics.drawCircle(0,0,1.5);frame.graphics.endFill();
            for(var i:int=0;i<4;i++) {
                var point:Sprite=new Sprite();
                point.graphics.beginFill(PALE_GREEN,1);point.graphics.drawCircle(0,0,2.2);point.graphics.endFill();
                point.x=(i%2==0?-1:1)*28;
                point.y=(i<2?-1:1)*28;
                locatorLights.push(point);motion.addChild(point);
            }
            motion.filters=[new GlowFilter(GREEN,0.56,5,5,1.0,1)];
        }

        private function drawScanProjection():void {
            halo.graphics.lineStyle(1.4,GREEN,0.6);
            drawEllipseArc(halo.graphics,43,32,-2.82,-0.32,16);
            drawEllipseArc(halo.graphics,43,32,0.34,2.84,16);
            halo.filters=[new GlowFilter(GREEN,0.48,9,9,1.1,1)];
            drawCenter(frame.graphics);
            motion.graphics.beginFill(GREEN,0.22);
            motion.graphics.drawRect(-31,-5,62,10);
            motion.graphics.endFill();
            motion.graphics.lineStyle(5,DARK,1);
            motion.graphics.moveTo(-31,0);motion.graphics.lineTo(31,0);
            motion.graphics.lineStyle(2.5,PALE_GREEN,1);
            motion.graphics.moveTo(-31,0);motion.graphics.lineTo(31,0);
            motion.filters=[new GlowFilter(GREEN,0.7,8,8,1.25,1)];
        }

        private function drawCenter(graphics:Graphics):void {
            graphics.lineStyle(4,DARK,1);
            graphics.moveTo(-8,0);graphics.lineTo(-3,0);
            graphics.moveTo(3,0);graphics.lineTo(8,0);
            graphics.moveTo(0,-8);graphics.lineTo(0,-3);
            graphics.moveTo(0,3);graphics.lineTo(0,8);
            graphics.lineStyle(2,PALE_GREEN,1);
            graphics.moveTo(-8,0);graphics.lineTo(-3,0);
            graphics.moveTo(3,0);graphics.lineTo(8,0);
            graphics.moveTo(0,-8);graphics.lineTo(0,-3);
            graphics.moveTo(0,3);graphics.lineTo(0,8);
            graphics.beginFill(PALE_GREEN,1);graphics.drawCircle(0,0,2.1);graphics.endFill();
        }

        private function drawRingSegments(graphics:Graphics,radius:Number,gap:Number,
            color:uint,width:Number,alpha:Number):void {
            graphics.lineStyle(width,color,alpha);
            for(var quadrant:int=0;quadrant<4;quadrant++)
                drawArc(graphics,radius,quadrant*Math.PI/2+gap,(quadrant+1)*Math.PI/2-gap,12);
        }

        private function drawRoundedCorners(graphics:Graphics,radius:Number,corner:Number):void {
            var left:Number=-radius,right:Number=radius,top:Number=-radius,bottom:Number=radius;
            graphics.moveTo(left+corner,top);graphics.lineTo(left+corner*0.45,top);
            graphics.curveTo(left,top,left,top+corner*0.45);graphics.lineTo(left,top+corner);
            graphics.moveTo(right-corner,top);graphics.lineTo(right-corner*0.45,top);
            graphics.curveTo(right,top,right,top+corner*0.45);graphics.lineTo(right,top+corner);
            graphics.moveTo(right,bottom-corner);graphics.lineTo(right,bottom-corner*0.45);
            graphics.curveTo(right,bottom,right-corner*0.45,bottom);graphics.lineTo(right-corner,bottom);
            graphics.moveTo(left,bottom-corner);graphics.lineTo(left,bottom-corner*0.45);
            graphics.curveTo(left,bottom,left+corner*0.45,bottom);graphics.lineTo(left+corner,bottom);
        }

        private function drawEllipseArc(graphics:Graphics,rx:Number,ry:Number,
            start:Number,end:Number,steps:int):void {
            graphics.lineStyle(6,DARK,1);
            for(var i:int=0;i<=steps;i++) {
                var angle:Number=start+(end-start)*i/steps;
                var x:Number=Math.cos(angle)*rx,y:Number=Math.sin(angle)*ry;
                if(i==0)graphics.moveTo(x,y);else graphics.lineTo(x,y);
            }
            graphics.lineStyle(3.0,GREEN,1);
            for(i=0;i<=steps;i++) {
                angle=start+(end-start)*i/steps;
                x=Math.cos(angle)*rx;y=Math.sin(angle)*ry;
                if(i==0)graphics.moveTo(x,y);else graphics.lineTo(x,y);
            }
        }

        private function drawArc(graphics:Graphics,radius:Number,start:Number,end:Number,steps:int):void {
            for(var i:int=0;i<=steps;i++) {
                var angle:Number=start+(end-start)*i/steps;
                var x:Number=Math.cos(angle)*radius,y:Number=Math.sin(angle)*radius;
                if(i==0)graphics.moveTo(x,y);else graphics.lineTo(x,y);
            }
        }

        private function animate(event:Event):void {
            var now:int=getTimer();
            if(lastFrame==0){lastFrame=now;return;}
            var elapsed:Number=Math.min((now-lastFrame)/1000,0.05);
            lastFrame=now;phase+=elapsed;
            halo.alpha=0.78+0.16*Math.sin(phase*3.2);
            if(style==C1)motion.rotation=(motion.rotation+8*elapsed)%360;
            else if(style==C2) {
                for(var i:int=0;i<locatorLights.length;i++)
                    locatorLights[i].alpha=0.58+0.4*(0.5+0.5*Math.sin(phase*2.6-i*0.9));
            } else motion.y=-19+38*(0.5+0.5*Math.sin(phase*1.8));
        }
    }
}
