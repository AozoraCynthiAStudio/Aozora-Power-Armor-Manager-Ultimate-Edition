package aozora.powerarmor {
    import flash.display.MovieClip;
    import flash.display.Sprite;
    import flash.events.Event;
    import flash.display.StageAlign;
    import flash.display.StageScaleMode;
    import flash.display.Bitmap;
    import flash.display.PixelSnapping;
    import flash.display.Loader;
    import flash.display.LoaderInfo;
    import flash.display.GradientType;
    import flash.events.IOErrorEvent;
    import flash.net.URLRequest;
    import flash.geom.Matrix;
    import flash.utils.getTimer;

    public class AozoraPowerArmorMenu extends MovieClip {
        public var BGSCodeObj:Object = {};
        public var Menu_mc:PowerArmorPanel;
        private var attempts:int = 0;
        private const targetMarker:Sprite = new Sprite();
        private var markerStyle:int=1;
        private const halo:Sprite = new Sprite();
        private const mascotBody:Sprite = new Sprite();
        private var mascot:Bitmap;
        private var displayedIconSize:Number=NaN;
        private var previousAnimationTime:int=0;
        private var breathingPhase:Number=0;
        private var imageBridge:Object;
        private var texturesRequested:Boolean=false;
        private var textureWaitFrames:int=0;
        private var pendingTextures:Array=[];
        private var markerRequested:Boolean=false;
        private var markerReady:Boolean=false;
        private var targetX:Number=0, targetY:Number=0, targetDistance:Number=4;

        public function AozoraPowerArmorMenu() {
            Menu_mc = new PowerArmorPanel();
            Menu_mc.name = "Menu_mc";
            Menu_mc.BGSCodeObj = BGSCodeObj;
            BGSCodeObj.ProcessUserEvent = Menu_mc.ProcessUserEvent;
            targetMarker.mouseEnabled=false;targetMarker.mouseChildren=false;targetMarker.visible=false;
            halo.mouseEnabled=false;halo.mouseChildren=false;
            var gradient:Matrix=new Matrix();
            gradient.createGradientBox(192,192,0,-96,-96);
            halo.graphics.beginGradientFill(GradientType.RADIAL,
                [0xB4FFF2,0xB4FFF2,0xB4FFF2,0xB4FFF2],
                [0.06,0.40,0.18,0],[0,110,190,255],gradient);
            halo.graphics.drawCircle(0,0,96);
            halo.graphics.endFill();
            targetMarker.addChild(halo);
            targetMarker.addChild(mascotBody);
            addChild(targetMarker);addChild(Menu_mc);
            addEventListener(Event.ADDED_TO_STAGE,configureStage);
            addEventListener(Event.ENTER_FRAME,animateTargetMarker);
            if(stage)configureStage(null);
            addEventListener(Event.ENTER_FRAME, initialize);
            addEventListener(Event.ENTER_FRAME, requestTextures);
        }

        public function onF4SEObjCreated(codeObject:Object):void {
            if(codeObject && codeObject.MountImage is Function) imageBridge=codeObject;
        }

        private function requestTextures(event:Event):void {
            if(!imageBridge) onF4SEObjCreated(this["f4se"]);
            if(!imageBridge || !stage) {
                if(attempts>=120 || ++textureWaitFrames>=120) {
                    reportTexture("image bridge","MountImage unavailable");
                    removeEventListener(Event.ENTER_FRAME,requestTextures);
                }
                return;
            }
            removeEventListener(Event.ENTER_FRAME,requestTextures);
            if(texturesRequested)return;
            texturesRequested=true;
            loadTexture("frame",1024,1536,Menu_mc.SetFrameArt);
            loadTexture("watermark",544,724,Menu_mc.SetWatermarkArt);
            loadTexture("vault-mark",512,512,Menu_mc.SetTitleArt);
            loadTexture("target-mascot",512,512,setMascotArt);
        }

        private function loadTexture(key:String,width:int,height:int,accept:Function):void {
            var loader:Loader=new Loader();
            var id:String="APMU_036_"+key.split("-").join("_");
            var info:LoaderInfo=loader.contentLoaderInfo;
            var complete:Function;
            var failed:Function;
            var release:Function=function():void {
                info.removeEventListener(Event.COMPLETE,complete);
                info.removeEventListener(IOErrorEvent.IO_ERROR,failed);
                var index:int=pendingTextures.indexOf(loader);
                if(index>=0)pendingTextures.splice(index,1);
            };
            complete=function(event:Event):void {
                var bitmap:Bitmap=loader.content as Bitmap;
                try {
                    if(!bitmap || !bitmap.bitmapData) {
                        reportTexture(key,"Loaded without bitmap data");
                        return;
                    }
                    var actualWidth:int=bitmap.bitmapData.width;
                    var actualHeight:int=bitmap.bitmapData.height;
                    if(actualWidth!=width || actualHeight!=height) {
                        reportTexture(key,"Unexpected texture "+actualWidth+"x"+actualHeight+"; expected "+width+"x"+height);
                        return;
                    }
                    accept(bitmap);
                    reportTexture(key,"Ready "+actualWidth+"x"+actualHeight);
                } finally {release();}
            };
            failed=function(event:IOErrorEvent):void {release();reportTexture(key,event.text);};
            try {
                if(!imageBridge.MountImage("AozoraPowerArmorMenu","Interface\\AozoraPowerArmor\\"+key+".dds",id)) {
                    reportTexture(key,"MountImage rejected");
                    return;
                }
                info.addEventListener(Event.COMPLETE,complete);
                info.addEventListener(IOErrorEvent.IO_ERROR,failed);
                pendingTextures.push(loader);
                loader.load(new URLRequest("img://"+id));
            } catch(error:Error) {release();reportTexture(key,error.message);}
        }

        private function reportTexture(key:String,result:String):void {
            if(BGSCodeObj.ReportTexture is Function) BGSCodeObj.ReportTexture(key,result);
        }

        private function setMascotArt(bitmap:Bitmap):void {
            if(mascot && mascot.parent)mascot.parent.removeChild(mascot);
            mascot=bitmap;
            mascotBody.addChild(mascot);
            mascot.smoothing=true;
            mascot.pixelSnapping=PixelSnapping.NEVER;
            mascot.width=mascot.height=96;
            mascot.x=mascot.y=-48;
            mascot.alpha=1;
            markerReady=true;
            placeTargetMarker();
            refreshMarkerVisibility();
        }
        private function configureStage(event:Event):void {
            removeEventListener(Event.ADDED_TO_STAGE,configureStage);
            stage.scaleMode=StageScaleMode.NO_SCALE;stage.align=StageAlign.TOP_LEFT;
            stage.addEventListener(Event.RESIZE,alignPanel);alignPanel(null);
        }
        private function alignPanel(event:Event):void {
            if(!stage || !Menu_mc)return;
            var factor:Number=Math.min(stage.stageHeight/720,stage.stageWidth/520);
            Menu_mc.scaleX=Menu_mc.scaleY=factor;
            Menu_mc.x=Math.max(0,stage.stageWidth*0.9875-PowerArmorPanel.PANEL_W*factor);
            Menu_mc.y=Math.max(0,(stage.stageHeight-PowerArmorPanel.PANEL_H*factor)/2);
            Menu_mc.RefreshScale();
            placeTargetMarker();
        }
        public function SetTargetMarker(visible:Boolean, x:Number, y:Number, meters:Number=4, style:int=1):void {
            markerRequested=visible;
            markerStyle=style;
            targetX = x;
            targetY = y;
            targetDistance = isFinite(meters) ? meters : 4;
            Menu_mc.UpdateTargetDistance(targetDistance);
            placeTargetMarker();
            refreshMarkerVisibility();
        }

        private function placeTargetMarker():void {
            if (!stage) return;
            var displayScale:Number = Math.min(stage.stageHeight / 720, stage.stageWidth / 520);
            targetMarker.scaleX = targetMarker.scaleY = displayScale;
            targetMarker.x=(markerStyle==1?Math.min(1,targetX+0.008):targetX)*stage.stageWidth;
            targetMarker.y=targetY*stage.stageHeight;
        }

        private function refreshMarkerVisibility():void {
            halo.visible=mascotBody.visible=markerStyle==1;
            var show:Boolean=markerRequested && markerStyle==1 && markerReady;
            if(show && !targetMarker.visible) {
                displayedIconSize=markerIconSize();
                previousAnimationTime=getTimer();
                targetMarker.alpha=0;
                updateMascot();
            }
            targetMarker.visible=show;
        }

        private function markerIconSize():Number {
            var distance:Number=Math.max(3,targetDistance);
            // A gentle perspective falloff, bounded so distant targets remain legible.
            return Math.max(76,96*Math.pow(3/distance,0.18));
        }

        private function updateMascot():void {
            var now:int=getTimer();
            var seconds:Number=Math.max(0,Math.min(0.10,(now-previousAnimationTime)/1000));
            previousAnimationTime=now;
            targetMarker.alpha=Math.min(1,targetMarker.alpha+seconds/0.10);
            var desiredSize:Number=markerIconSize();
            if(isNaN(displayedIconSize))displayedIconSize=desiredSize;
            else displayedIconSize+=(desiredSize-displayedIconSize)*(1-Math.exp(-10*seconds));
            breathingPhase=(breathingPhase+seconds*2*Math.PI/2.4)%(2*Math.PI);
            // Rounded triangle: continuous motion at the loop boundary, with brief
            // smooth reversals instead of the cosine curve's long endpoint easing.
            var pulse:Number=0.5+0.5*Math.asin(0.98*Math.sin(breathingPhase))/Math.asin(0.98);
            var iconSize:Number=displayedIconSize*(0.95+0.10*pulse);
            mascotBody.scaleX=mascotBody.scaleY=iconSize/96;
            var haloRadius:Number=iconSize*0.70;
            halo.alpha=0.45+0.50*pulse;
            halo.scaleX=halo.scaleY=haloRadius/96*(0.92+0.16*pulse);
        }

        private function animateTargetMarker(event:Event):void {
            if (markerStyle!=1 || !targetMarker.visible || !stage) return;
            updateMascot();
        }

        private function initialize(event:Event):void {
            if (BGSCodeObj.Initialize is Function) {
                removeEventListener(Event.ENTER_FRAME, initialize);
                BGSCodeObj.Initialize();
            } else if (++attempts >= 120) {
                removeEventListener(Event.ENTER_FRAME, initialize);
                Menu_mc.ShowMessage("Backend unavailable. Bay data cannot be loaded.");
            }
        }
    }
}
