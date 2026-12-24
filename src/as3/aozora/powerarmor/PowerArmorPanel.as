package aozora.powerarmor {
    import flash.display.Bitmap;
    import flash.display.DisplayObject;
    import flash.display.Graphics;
    import flash.geom.Rectangle;
    import flash.display.Shape;
    import flash.display.Sprite;
    import flash.events.Event;
    import flash.events.MouseEvent;
    import flash.events.FocusEvent;
    import flash.events.KeyboardEvent;
    import flash.events.TextEvent;
    import flash.text.TextFieldType;
    import flash.geom.ColorTransform;
    import flash.geom.Point;
    import flash.utils.getTimer;
    import flash.text.TextField;
    import flash.text.TextFieldAutoSize;
    import flash.text.TextFormat;

    public class PowerArmorPanel extends Sprite {
        public var BGSCodeObj:Object;


        public static const PANEL_W:Number=365, PANEL_H:Number=570;
        private static const CONTENT_X:Number=51, CONTENT_W:Number=263;
        private static const HEADER_Y:Number=45, TARGET_Y:Number=98, PAGE_Y:Number=135;
        private static const LIST_Y:Number=172, LIST_H:Number=315, ROW_H:Number=29, ROW_GAP:Number=2.5;
        private static const TARGET_STEP:Number=38, TARGET_ROW_H:Number=31, TARGET_LIST_H:Number=308;
        private static const FOOTER_Y:Number=493;
        private static const IVORY:uint=0xE8EEF0, MUTED:uint=0x9DAEAE, BOUND_CYAN:uint=0x65E7FF;
        private static const BOUND_AMBER:uint=0xFFC857, BACKGROUND:uint=0x061013;

        private var snapshot:Object, slots:Array;
        private static const INVENTORY_STEP:int=32, INVENTORY_ROWS:int=8;
        private var inventoryOffset:int=0, inventoryMaxOffset:int=0;
        private var inventoryScroll:Sprite;
        private var selected:int=0, rows:Array=[], detailParts:Array=[], targetRows:Array=[];
        private var screen:String="main", device:int=1, scrollMode:String="";
        private var accent:uint=0xD18FFF, boundColor:uint=BOUND_CYAN;
        private var accentR:Number=0.82, accentG:Number=0.58, accentB:Number=1.0;
        private var resultSerial:Number=0, targetIndex:int=-1, seenScan:Number=0, committingTarget:Number=0;
        private var clickTarget:Number=0, clickScan:Number=0, clickTime:int=0;
        private var mainOffset:Number=0, targetOffset:Number=0, dragging:String="", dragOffset:Number=0;
        private var draft:String="", editSlot:int=-1, paletteIndex:int=0;
        private var palette:Array=[], paletteCells:Array=[], paletteLabels:Array=[], modalHints:Array=[];
        private var editing:Boolean=false, pending:Boolean=false, picking:Boolean=false;
        private var confirmedAction:int=0, confirmedSlot:int=0;
        private var deploymentStatus:TextField;
        private var confirmedRevision:Number=0, confirmedSession:Number=0, message:String="";

        private var surface:Shape, watermark:Bitmap, frame:Bitmap, lightLayer:Sprite;
        private var mainPage:Sprite, detailPage:Sprite, nearbyPage:Sprite, modalLayer:Sprite;
        private var overlay:Sprite;
        private var noticeOpen:Boolean=false;
        private var rowViewport:Sprite, rowsLayer:Sprite, mainScroll:Sprite, targetViewport:Sprite, targetLayer:Sprite, targetScroll:Sprite;
        private var renameHint:TextField;
        private var renameSelection:Shape;
        private var paintedStart:int=-1, paintedEnd:int=-1, paintedScroll:int=-1;
        private var paintedText:String="";
        private var mainFooter:Sprite, detailFooter:Sprite, nearbyFooter:Sprite, modalFooter:Sprite;
        private var pageText:TextField, targetName:TextField, targetDistance:TextField;
        private var mainStatus:TextField, detailStatus:TextField, nearbyStatus:TextField;
        private var detailName:TextField, detailState:TextField, editor:TextField;
        private var titleArt:Bitmap;

        public function PowerArmorPanel() {
            frame=new Bitmap();addChild(frame);
            surface=new Shape();addChild(surface);
            watermark=new Bitmap();addChild(watermark);
            mainPage=new Sprite();detailPage=new Sprite();nearbyPage=new Sprite();modalLayer=new Sprite();lightLayer=new Sprite();
            addChild(mainPage);addChild(detailPage);addChild(nearbyPage);addChild(modalLayer);
            addChild(lightLayer);
            lightLayer.mouseEnabled=false;lightLayer.mouseChildren=false;lightLayer.visible=false;
            drawSurface();drawWatermark();drawFrameLights();
            buildMainPage();buildDetailsPage();buildNearbyPage();
            detailPage.visible=false;nearbyPage.visible=false;
            addEventListener(MouseEvent.MOUSE_WHEEL,onMouseWheel);
            addEventListener(MouseEvent.MOUSE_MOVE,onMouseMove);
        }

        private static const DISPLAY_KEYS:Object={
            "Primary bay unbound.":"$APMU_PRIMARY_UNBOUND",
            "Warehouse records corrupt, unsupported or duplicated. Data protected.":"$APMU_PROTECTED_BAD_DATA",
            "Duplicate identities or invalid states found. Warehouse protected.":"$APMU_PROTECTED_DUPLICATE_ID",
            "BAY DETAILS":"$APMU_BAY_DETAILS",
            "NEARBY TARGETS":"$APMU_NEARBY_TARGETS",
            "TARGET":"$APMU_TARGET",
            "No power armor captured":"$APMU_NO_POWER_ARMOR_CAPTURED",
            "Power Armor":"$APMU_GENERIC_FRAME",
            "SPACE":"$APMU_PALETTE_SPACE",
            "INPUT":"$APMU_PALETTE_INPUT",
            "DEL":"$APMU_PALETTE_DELETE",
            "Transfer failed. Original state restored.":"$APMU_TRANSFER_FAILED_RESTORED",
            "Operation canceled. Original bay safely restored.":"$APMU_OPERATION_CANCELED_RESTORED",
            "BAY":"$APMU_BAY",
            "STATUS":"$APMU_STATUS",
            "FRAME INVENTORY":"$APMU_FRAME_INVENTORY",
            "Select a frame to align the camera":"$APMU_SELECT_A_FRAME_TO_ALIGN_THE_CAMERA",
            "Scanning visible power armor…":"$APMU_SCANNING_VISIBLE_POWER_ARMOR",
            "Camera aligning with selected frame":"$APMU_CAMERA_ALIGNING_WITH_SELECTED_FRAME",
            "Select a frame; camera turns to it":"$APMU_SELECT_A_FRAME_CAMERA_TURNS_TO_IT",
            "No visible power armor in range.":"$APMU_NO_VISIBLE_POWER_ARMOR_IN_RANGE",
            "Empty bay":"$APMU_EMPTY_BAY",
            "Loading…":"$APMU_LOADING",
            "Frame unavailable":"$APMU_FRAME_UNAVAILABLE",
            "No items in frame":"$APMU_NO_ITEMS_IN_FRAME",
            "Empty Bay":"$APMU_EMPTY_BAY_LABEL",
            "Primary Power Armor":"$APMU_PRIMARY_POWER_ARMOR",
            "Combat Reserve":"$APMU_COMBAT_RESERVE",
            "Collection":"$APMU_COLLECTION",
            "Mission Reserve":"$APMU_MISSION_RESERVE",
            "Stored · Unnamed":"$APMU_STORED_UNNAMED",
            "Busy":"$APMU_BUSY",
            "Empty":"$APMU_EMPTY",
            "Stored":"$APMU_STORED",
            "Deployed":"$APMU_DEPLOYED",
            "Protected":"$APMU_PROTECTED",
            "Unknown":"$APMU_UNKNOWN",
            "DEPLOY":"$APMU_DEPLOY",
            "RECALL":"$APMU_RECALL",
            "RECOVER":"$APMU_RECOVER",
            "STORE":"$APMU_STORE",
            "DETAILS":"$APMU_DETAILS",
            "NEARBY":"$APMU_NEARBY",
            "BIND":"$APMU_BIND",
            "UNBIND":"$APMU_UNBIND",
            "RENAME":"$APMU_RENAME",
            "BACK":"$APMU_BACK",
            "USE TARGET":"$APMU_USE_TARGET",
            "Copied to clipboard.":"$APMU_COPIED",
            "Select text before copying.":"$APMU_SELECT_BEFORE_COPY",
            "Clipboard unavailable. Try again.":"$APMU_CLIPBOARD_ERROR",
            "Name limit reached. Text clipped.":"$APMU_PASTE_CLIPPED",
            "CONFIRM":"$APMU_CONFIRM",
            "CANCEL":"$APMU_CANCEL",
            "SAVE":"$APMU_SAVE",
            "STORE POWER ARMOR":"$APMU_STORE_POWER_ARMOR",
            "DEPLOY STORED ARMOR":"$APMU_DEPLOY_STORED_ARMOR",
            "RECALL PRIMARY ARMOR":"$APMU_RECALL_PRIMARY_ARMOR",
            "BIND PRIMARY BAY":"$APMU_BIND_PRIMARY_BAY",
            "UNBIND PRIMARY BAY":"$APMU_UNBIND_PRIMARY_BAY",
            "CHECK / RESTORE":"$APMU_CHECK_RESTORE",
            "RENAME BAY":"$APMU_RENAME_BAY",
            "Enter a name for this storage bay.":"$APMU_ENTER_A_NAME_FOR_THIS_STORAGE_BAY",
            "Deployment did not complete. Armor is still stored.":"$APMU_DEPLOYMENT_STILL_STORED",
            "Deployment is still processing.":"$APMU_DEPLOYMENT_STILL_PROCESSING",
            "CANCEL DEPLOYMENT":"$APMU_CANCEL_DEPLOYMENT",
            "CLOSE":"$APMU_CLOSE_WAREHOUSE",
            "Deploying power armor...":"$APMU_DEPLOYING_ARMOR",
            "Recalling power armor...":"$APMU_RECALLING_ARMOR",
            "WAITING FOR VERIFICATION":"$APMU_WAITING_FOR_VERIFICATION",
            "Wait for the warehouse to finish loading.":"$APMU_WAIT_FOR_THE_WAREHOUSE_TO_FINISH_LOADING",
            "Primary binding is unavailable while the warehouse is read-only.":"$APMU_PRIMARY_BINDING_IS_UNAVAILABLE_WHILE_THE_WAREHOUSE_IS_READ_ONLY",
            "Wait for the current operation to finish.":"$APMU_WAIT_FOR_THE_CURRENT_OPERATION_TO_FINISH",
            "Check / restore the primary bay first.":"$APMU_CHECK_RESTORE_THE_PRIMARY_BAY_FIRST",
            "Deploy the primary armor before unbinding.":"$APMU_DEPLOY_THE_PRIMARY_ARMOR_BEFORE_UNBINDING",
            "Select a power armor frame to bind.":"$APMU_SELECT_A_POWER_ARMOR_FRAME_TO_BIND",
            "This bay cannot be renamed right now.":"$APMU_THIS_BAY_CANNOT_BE_RENAMED_RIGHT_NOW",
            "Request rejected by native bridge. Check the F4SE log.":"$APMU_REQUEST_REJECTED_BY_NATIVE_BRIDGE_CHECK_THE_F4SE_LOG",
            "Invalid snapshot. Operations stopped.":"$APMU_INVALID_SNAPSHOT_OPERATIONS_STOPPED",
            "Aim at a power armor frame or open Nearby (T / RB).":"$APMU_AIM_AT_A_POWER_ARMOR_FRAME_OR_OPEN_NEARBY_T_RB",
            "Backend unavailable. Bay data cannot be loaded.":"$APMU_BACKEND_UNAVAILABLE_BAY_DATA_CANNOT_BE_LOADED",
            "Bay renamed. Names are saved with your game.":"$APMU_BAY_RENAMED_NAMES_ARE_SAVED_WITH_YOUR_GAME",
            "Invalid bay number.":"$APMU_INVALID_BAY_NUMBER",
            "Bay 01 has a reserved primary armor name.":"$APMU_BAY_01_HAS_A_RESERVED_PRIMARY_ARMOR_NAME",
            "Use 1-48 valid characters, not only spaces or control characters.":"$APMU_USE_1_48_VALID_CHARACTERS_NOT_ONLY_SPACES_OR_CONTROL_CHARACTERS",
            "Save data is protected. Changes are blocked.":"$APMU_SAVE_DATA_IS_PROTECTED_CHANGES_ARE_BLOCKED",
            "No captured target. Close the menu, aim at power armor, then reopen.":"$APMU_NO_CAPTURED_TARGET_CLOSE_THE_MENU_AIM_AT_POWER_ARMOR_THEN_REOPEN",
            "Target is not a valid power armor frame.":"$APMU_TARGET_IS_NOT_A_VALID_POWER_ARMOR_FRAME",
            "Target is out of range or in a different space.":"$APMU_TARGET_IS_OUT_OF_RANGE_OR_IN_A_DIFFERENT_SPACE",
            "Armor is occupied or being entered. Movement is blocked.":"$APMU_ARMOR_IS_OCCUPIED_OR_BEING_ENTERED_MOVEMENT_IS_BLOCKED",
            "Armor must be unowned or owned by the player.":"$APMU_ARMOR_MUST_BE_UNOWNED_OR_OWNED_BY_THE_PLAYER",
            "Armor operations are blocked during combat.":"$APMU_ARMOR_OPERATIONS_ARE_BLOCKED_DURING_COMBAT",
            "Bay occupied. No overwrite allowed. Deploy and unbind primary armor first.":"$APMU_BAY_OCCUPIED_NO_OVERWRITE_ALLOWED_DEPLOY_AND_UNBIND_PRIMARY_ARMOR_FIRST",
            "This armor is already assigned to another bay.":"$APMU_THIS_ARMOR_IS_ALREADY_ASSIGNED_TO_ANOTHER_BAY",
            "No primary armor is bound to bay 01.":"$APMU_NO_PRIMARY_ARMOR_IS_BOUND_TO_BAY_01",
            "An operation or recovery is in progress. Please wait.":"$APMU_AN_OPERATION_OR_RECOVERY_IS_IN_PROGRESS_PLEASE_WAIT",
            "Confirmation expired: save, target, or bay state changed.":"$APMU_CONFIRMATION_EXPIRED_SAVE_TARGET_OR_BAY_STATE_CHANGED",
            "Checking saved references. Operations are temporarily blocked.":"$APMU_CHECKING_SAVED_REFERENCES_OPERATIONS_ARE_TEMPORARILY_BLOCKED",
            "Alias bind/release was not verified. Records retained.":"$APMU_ALIAS_BIND_RELEASE_WAS_NOT_VERIFIED_RECORDS_RETAINED",
            "Recorded reference not found. Bay protected.":"$APMU_RECORDED_REFERENCE_NOT_FOUND_BAY_PROTECTED",
            "FormID mapping failed. Old-ID lookup and overwrite blocked.":"$APMU_FORMID_MAPPING_FAILED_OLD_ID_LOOKUP_AND_OVERWRITE_BLOCKED",
            "No safe landing found. Try a clear, level area.":"$APMU_LANDING_UNAVAILABLE",
            "Deployment position is invalid. Wait for the area to finish loading.":"$APMU_LANDING_INVALID",
            "Armor reached the destination but its model did not load. Check the bay.":"$APMU_MODEL_MISSING",
            "Power armor movement failed.":"$APMU_NO_SAFE_DEPLOYMENT_POSITION_OR_REFERENCE_MOVEMENT_FAILED",
            "Armor enable state was not verified.":"$APMU_ARMOR_ENABLE_STATE_WAS_NOT_VERIFIED",
            "Verification timed out. Original-state recovery is required.":"$APMU_VERIFICATION_TIMED_OUT_ORIGINAL_STATE_RECOVERY_IS_REQUIRED",
            "Rollback failed. Reference and journal protected. Recovery may be retried.":"$APMU_ROLLBACK_FAILED_REFERENCE_AND_JOURNAL_PROTECTED_RECOVERY_MAY_BE_RETRIED",
            "Warehouse records are corrupt. Changes blocked.":"$APMU_WAREHOUSE_RECORDS_ARE_CORRUPT_CHANGES_BLOCKED",
            "Unsupported save-record version.":"$APMU_UNSUPPORTED_SAVE_RECORD_VERSION",
            "Invalid operation for this state. Deploy stored primary armor first.":"$APMU_INVALID_OPERATION_FOR_THIS_STATE_DEPLOY_STORED_PRIMARY_ARMOR_FIRST",
            "Alias identity conflict. Automatic takeover and overwrite blocked.":"$APMU_ALIAS_IDENTITY_CONFLICT_AUTOMATIC_TAKEOVER_AND_OVERWRITE_BLOCKED",
            "Unfinished operation needs recovery. Records retained.":"$APMU_UNFINISHED_OPERATION_NEEDS_RECOVERY_RECORDS_RETAINED",
            "Alias controller unavailable. Check the ESP and PEX files.":"$APMU_ALIAS_CONTROLLER_UNAVAILABLE_CHECK_THE_ESP_AND_PEX_FILES",
            "Operation canceled.":"$APMU_OPERATION_CANCELED",
            "Another menu has focus. Return to gameplay before using the primary hotkey.":"$APMU_ANOTHER_MENU_HAS_FOCUS_RETURN_TO_GAMEPLAY_BEFORE_USING_THE_PRIMARY_HOTKEY",
            "Legacy PowerArmorMgr DLL detected. Concurrent armor controllers are blocked.":"$APMU_LEGACY_POWERARMORMGR_DLL_DETECTED_CONCURRENT_ARMOR_CONTROLLERS_ARE_BLOCKED",
            "Unknown operation error. Records protected.":"$APMU_UNKNOWN_OPERATION_ERROR_RECORDS_PROTECTED",
            "Armor operation verified and complete.":"$APMU_ARMOR_OPERATION_VERIFIED_AND_COMPLETE",
            "Operation complete.":"$APMU_OPERATION_COMPLETE",
            "Original position and state restored and verified.":"$APMU_ORIGINAL_POSITION_AND_STATE_RESTORED_AND_VERIFIED",
            "Deployed armor is unavailable. Wait for the exit animation and try again.":"$APMU_DEPLOYED_ARMOR_IS_UNAVAILABLE_WAIT_FOR_THE_EXIT_ANIMATION_AND_TRY_AGAIN",
            "Selected armor is no longer visible or in range.":"$APMU_SELECTED_ARMOR_IS_NO_LONGER_VISIBLE_OR_IN_RANGE",
            "Reference, alias and expected visibility verified. Protection released.":"$APMU_REFERENCE_ALIAS_AND_EXPECTED_VISIBILITY_VERIFIED_PROTECTION_RELEASED",
            "Another menu is blocking target search.":"$APMU_ANOTHER_MENU_IS_BLOCKING_TARGET_SEARCH",
            "A warehouse operation is still running.":"$APMU_A_WAREHOUSE_OPERATION_IS_STILL_RUNNING",
            "Player or current cell is unavailable.":"$APMU_PLAYER_OR_CURRENT_CELL_IS_UNAVAILABLE",
            "The active camera is unavailable.":"$APMU_THE_ACTIVE_CAMERA_IS_UNAVAILABLE",
            "Nearby furniture was found but no references matched the power armor frame record.":"$APMU_NEARBY_FURNITURE_WAS_FOUND_BUT_NO_REFERENCES_MATCHED_THE_POWER_ARMOR_FRAME_RECORD",
            "No power armor frame records were found in loaded references.":"$APMU_NO_POWER_ARMOR_FRAME_RECORDS_WERE_FOUND_IN_LOADED_REFERENCES",
            "Nearby frames have no loaded 3D model.":"$APMU_NEARBY_FRAMES_HAVE_NO_LOADED_3D_MODEL",
            "Nearby frames are blocked from the camera.":"$APMU_NEARBY_FRAMES_ARE_BLOCKED_FROM_THE_CAMERA",
            "Nearby frames were outside the camera view or search range.":"$APMU_NEARBY_FRAMES_WERE_OUTSIDE_THE_CAMERA_VIEW_OR_SEARCH_RANGE",
            "High-risk state lacks original-position evidence. Protection retained. Check logs.":"$APMU_HIGH_RISK_STATE_LACKS_ORIGINAL_POSITION_EVIDENCE_PROTECTION_RETAINED_CHECK_LOGS",
            "Recheck queued. Waiting for all aliases. Abnormal records stay protected.":"$APMU_RECHECK_QUEUED_WAITING_FOR_ALL_ALIASES_ABNORMAL_RECORDS_STAY_PROTECTED",
            "All 50 aliases checked. Existing abnormal records remain protected.":"$APMU_ALL_50_ALIASES_CHECKED_EXISTING_ABNORMAL_RECORDS_REMAIN_PROTECTED"
        };
        private var displayTranslations:Object={};
        public function ApplyDisplayTranslations(table:String):void {
            for each(var line:String in table.split(/\r?\n/)){
                var tab:int=line.indexOf("\t");
                if(tab>0)displayTranslations[line.substring(0,tab)]=line.substring(tab+1);
            }
            rebuildPages();
        }

        private function localText(text:String):String {
            var key:String=DISPLAY_KEYS.hasOwnProperty(text)?String(DISPLAY_KEYS[text]):"";
            return key.length&&displayTranslations.hasOwnProperty(key)?String(displayTranslations[key]):text;
        }

        private function makeText(parent:Sprite,text:String,x:Number,y:Number,w:Number,h:Number,
            size:Number,color:uint=IVORY,bold:Boolean=false,align:String="left"):TextField {
            var field:TextField=new TextField();field.x=x;field.y=y;field.width=w;field.height=h;
            field.autoSize=TextFieldAutoSize.NONE;
            field.defaultTextFormat=new TextFormat(bold?"$MAIN_Font_Bold":"$MAIN_Font",size,color,bold,false,false,null,null,align);
            field.embedFonts=false;field.selectable=false;field.mouseEnabled=false;field.text=localText(text);field.setTextFormat(field.defaultTextFormat);
            parent.addChild(field);return field;
        }

        private function fit(field:TextField,text:String,size:Number,minSize:Number=8,face:String="",translate:Boolean=true):void {
            var format:TextFormat=field.defaultTextFormat;
            if(face.length)format.font=face;
            format.size=size;

            field.defaultTextFormat=format;
            var shown:String=translate?localText(text):text;
            field.text=shown;field.setTextFormat(format);
            while(field.textWidth>field.width-4 && Number(format.size)>minSize) {
                format.size=Math.max(minSize,Number(format.size)-1);
                field.defaultTextFormat=format;
                field.setTextFormat(format);
            }
            text=shown;
            while(text.length && field.textWidth>field.width-4) {
                text=text.substr(0,text.length-1);
                field.text=text+"...";field.setTextFormat(format);
            }
        }

        private function drawSurface():void {
            var g:*=surface.graphics;
            g.clear();
            var baseR:Number=(BACKGROUND>>16)&255,baseG:Number=(BACKGROUND>>8)&255,baseB:Number=BACKGROUND&255;
            var panel:uint=(int(baseR*0.94+((accent>>16)&255)*0.06)<<16)|
                (int(baseG*0.94+((accent>>8)&255)*0.06)<<8)|int(baseB*0.94+(accent&255)*0.06);
            g.beginFill(panel,1);
            g.drawRoundRect(34,30,297,517,34,34);
            g.endFill();
        }

        private function tint(bitmap:Bitmap,color:uint,alpha:Number):void {
            bitmap.transform.colorTransform=new ColorTransform(0,0,0,alpha,(color>>16)&255,(color>>8)&255,color&255,0);
        }

        private function drawWatermark():void {
            if(!watermark.bitmapData)return;
            var factor:Number=Math.min(230/watermark.bitmapData.width,264/watermark.bitmapData.height);
            watermark.scaleX=watermark.scaleY=factor;
            watermark.x=316-watermark.width;
            watermark.y=201;
            tint(watermark,accent,0.24);
        }

        public function SetFrameArt(bitmap:Bitmap):void {
            if(frame.parent)frame.parent.removeChild(frame);
            frame=bitmap;
            addChildAt(frame,0);
            frame.smoothing=true;
            frame.width=PANEL_W;
            frame.height=PANEL_H;
            lightLayer.visible=true;
        }

        public function SetWatermarkArt(bitmap:Bitmap):void {
            var position:int=getChildIndex(watermark);
            removeChild(watermark);
            watermark=bitmap;
            addChildAt(watermark,position);
            watermark.smoothing=true;
            drawWatermark();
        }

        public function SetTitleArt(bitmap:Bitmap):void {
            titleArt=bitmap;
            layoutTitleArt();
        }

        private function layoutTitleArt():void {
            if(!titleArt)return;
            var page:Sprite=screen=="nearby"?nearbyPage:(screen=="details"?detailPage:mainPage);
            titleArt.smoothing=true;
            titleArt.scaleX=titleArt.scaleY=55/titleArt.bitmapData.width;
            titleArt.x=CONTENT_X+CONTENT_W-titleArt.width;
            titleArt.y=HEADER_Y+22-titleArt.height/2;
            tint(titleArt,accent,0.85);
            page.addChild(titleArt);
        }

        private function drawFrameLights():void {
            while(lightLayer.numChildren)lightLayer.removeChildAt(0);
            lightBar(0.445,0.035,0.110,0.006,0.94);
            lightBar(0.942,0.125,0.006,0.048,0.75);
            lightBar(0.052,0.482,0.006,0.102,0.62);
            lightBar(0.052,0.735,0.006,0.103,0.62);
            lightBar(0.942,0.735,0.006,0.103,0.62);
            lightBar(0.456,0.972,0.025,0.005,0.95);
            lightBar(0.490,0.972,0.019,0.005,0.95);
            lightBar(0.520,0.972,0.024,0.005,0.95);
        }

        private function lightBar(xp:Number,yp:Number,wp:Number,hp:Number,alpha:Number):void {
            var shape:Shape=new Shape();shape.graphics.beginFill(accent,alpha);
            shape.graphics.drawRoundRect(0,0,PANEL_W*wp,PANEL_H*hp,3,3);shape.graphics.endFill();
            shape.x=PANEL_W*xp;shape.y=PANEL_H*yp;lightLayer.addChild(shape);
        }

        private function drawHeader(parent:Sprite,title:String,main:Boolean):void {
            var kicker:TextField=makeText(parent,"AOZORA SYSTEMS",CONTENT_X+16,HEADER_Y,180,17,9.5,accent,true);
            var kickerFormat:TextFormat=kicker.defaultTextFormat;
            kickerFormat.letterSpacing=1.5;
            kicker.setTextFormat(kickerFormat);
            if(main) {
                var titleA:TextField=makeText(parent,"POWER ARMOR",CONTENT_X,HEADER_Y+15,135,26,18,IVORY,true);
                makeText(parent,"STORAGE",CONTENT_X+titleA.textWidth+7,HEADER_Y+15,95,26,18,accent,true);
            } else {
                var heading:TextField=makeText(parent,title,CONTENT_X,HEADER_Y+15,211,25,17,IVORY,true);
                fit(heading,title,17,12);
            }
            var line:Shape=new Shape();line.graphics.lineStyle(1,accent,0.30);
            line.graphics.moveTo(CONTENT_X+2,HEADER_Y+8);line.graphics.lineTo(CONTENT_X+13,HEADER_Y+8);
            line.graphics.moveTo(CONTENT_X,HEADER_Y+45);line.graphics.lineTo(CONTENT_X+CONTENT_W,HEADER_Y+45);parent.addChild(line);
        }

        private function buildMainPage():void {
            drawHeader(mainPage,"",true);
            var targetBg:Shape=new Shape();targetBg.graphics.beginFill(accent,0.075);
            targetBg.graphics.drawRect(CONTENT_X,TARGET_Y,CONTENT_W,30);targetBg.graphics.endFill();
            targetBg.graphics.beginFill(accent,0.92);targetBg.graphics.drawRect(CONTENT_X,TARGET_Y,2,30);targetBg.graphics.endFill();
            mainPage.addChild(targetBg);
            var led:Shape=new Shape();led.graphics.beginFill(accent,1);led.graphics.drawCircle(0,0,3.1);led.graphics.endFill();
            led.x=CONTENT_X+9;led.y=TARGET_Y+15;mainPage.addChild(led);
            makeText(mainPage,"TARGET",CONTENT_X+17,TARGET_Y+7,42,17,10,MUTED,true);
            targetName=makeText(mainPage,"No power armor captured",CONTENT_X+61,TARGET_Y+6,151,19,12,IVORY,true);
            targetDistance=makeText(mainPage,"—",CONTENT_X+217,TARGET_Y+6,39,19,12,accent,true,"right");
            buildPageNavigation(mainPage);
            rowViewport=new Sprite();rowViewport.x=CONTENT_X;rowViewport.y=LIST_Y;
            mainPage.addChild(rowViewport);
            rowsLayer=new Sprite();rowViewport.addChild(rowsLayer);
            for(var i:int=0;i<10;i++)makeRow(i);
            mainScroll=makeScrollbar(mainPage,321,LIST_Y,LIST_H,"main");
            mainFooter=new Sprite();mainPage.addChild(mainFooter);
            mainStatus=makeText(mainPage,"",CONTENT_X,FOOTER_Y+28,CONTENT_W,15,8,MUTED,false);
            mainStatus.visible=false;
            renderMain();
        }

        private function buildPageNavigation(parent:Sprite):void {
            var nav:Shape=new Shape();nav.graphics.beginFill(accent,0.055);
            nav.graphics.drawRoundRect(CONTENT_X,PAGE_Y,CONTENT_W,30,9,9);nav.graphics.endFill();
            nav.graphics.lineStyle(1,accent,0.55);nav.graphics.drawRoundRect(CONTENT_X,PAGE_Y,CONTENT_W,30,9,9);parent.addChild(nav);
            var previous:Sprite=arrowButton(parent,CONTENT_X+1,PAGE_Y+1,true);
            var next:Sprite=arrowButton(parent,CONTENT_X+CONTENT_W-27,PAGE_Y+1,false);
            previous.addEventListener(MouseEvent.CLICK,function(event:MouseEvent):void {setDevice(1);page(-1);});
            next.addEventListener(MouseEvent.CLICK,function(event:MouseEvent):void {setDevice(1);page(1);});
            pageText=makeText(parent,"1 / 5",CONTENT_X+52,PAGE_Y+6,CONTENT_W-104,18,14,accent,true,"center");
        }

        // Pointer feedback only. Never move keyboard focus or invoke an action.
        private var hoverMark:Shape;
        private function clearButtonHover():void {
            if(hoverMark)hoverMark.visible=false;
            hoverMark=null;
        }
        private function showButtonHover(button:Sprite):void {
            if(!button || !button.parent || dragging!="" || !button.mouseEnabled)return;
            if(overlay && !overlay.contains(button))return;
            var mark:Shape=button.getChildByName("pointerHighlight") as Shape;
            if(!mark || mark==hoverMark)return;
            clearButtonHover();
            hoverMark=mark;
            mark.visible=true;
        }
        private function onButtonPointer(event:MouseEvent):void {
            var button:Sprite=event.currentTarget as Sprite;
            if(event.type==MouseEvent.ROLL_OUT) {
                if(hoverMark && hoverMark.parent==button)clearButtonHover();
                return;
            }
            if(device==2 && (event.type!=MouseEvent.MOUSE_MOVE ||
                (event.stageX==lastPointerX && event.stageY==lastPointerY)))return;
            showButtonHover(button);
        }
        private function attachButtonHover(button:Sprite,w:Number,h:Number):void {
            var mark:Shape=new Shape();
            mark.name="pointerHighlight";mark.visible=false;
            mark.graphics.beginFill(accent,0.14);
            mark.graphics.drawRoundRect(0,1,w,h-2,6,6);
            mark.graphics.endFill();
            mark.graphics.lineStyle(1,accent,0.78);
            mark.graphics.moveTo(4,h-2);mark.graphics.lineTo(w-4,h-2);
            button.addChildAt(mark,0);
            button.mouseChildren=false;
            button.addEventListener(MouseEvent.ROLL_OVER,onButtonPointer);
            button.addEventListener(MouseEvent.ROLL_OUT,onButtonPointer);
            button.addEventListener(MouseEvent.MOUSE_MOVE,onButtonPointer);
            // Snapshot updates recreate the footer even under a stationary cursor.
            if(device==1 && stage && !isNaN(lastPointerX) && button.parent &&
                (button.parent==modalFooter || (button.parent.parent && button.parent.parent.visible)) &&
                button.mouseX>=0 && button.mouseX<w && button.mouseY>=0 && button.mouseY<h)
                showButtonHover(button);
        }

        private function arrowButton(parent:Sprite,x:Number,y:Number,left:Boolean):Sprite {
            var item:Sprite=new Sprite();item.x=x;item.y=y;item.buttonMode=true;item.focusRect=false;item.tabEnabled=false;
            item.graphics.beginFill(0xFFFFFF,0.001);item.graphics.drawRect(0,0,26,28);item.graphics.endFill();
            item.graphics.lineStyle(2,accent,0.96);item.graphics.moveTo(left?16:9,7);
            item.graphics.lineTo(left?10:15,14);item.graphics.lineTo(left?16:9,21);parent.addChild(item);
            attachButtonHover(item,26,28);return item;
        }

        private function makeRow(index:int):void {
            var row:Sprite=new Sprite();row.buttonMode=true;row.mouseChildren=true;row.focusRect=false;
            var number:TextField=makeText(row,"",7,5,22,17,12,MUTED,true);
            var name:TextField=makeText(row,"",31,4,139,18,12,IVORY,false);name.mouseEnabled=false;name.selectable=false;
            var icon:Sprite=new Sprite();icon.x=177;icon.y=5;row.addChild(icon);
            var state:TextField=makeText(row,"",192,5,62,16,10,MUTED,false,"right");
            row.addEventListener(MouseEvent.CLICK,function(event:MouseEvent):void {
                if(screen!="main"||overlay||editing||dragging!="")return;
                choose(int(selected/10)*10+index,false);
                HandleKey("confirm",1);
            });
            row.name="bay-"+index;
            rows.push({view:row,number:number,name:name,icon:icon,state:state,index:index});rowsLayer.addChild(row);
        }

        private function makeScrollbar(parent:Sprite,x:Number,y:Number,height:Number,kind:String):Sprite {
            var bar:Sprite=new Sprite();bar.name=kind+"Scroll";bar.x=x;bar.y=y;bar.buttonMode=true;
            bar.graphics.beginFill(0xFFFFFF,0.001);bar.graphics.drawRect(-3,0,10,height);bar.graphics.endFill();
            bar.addEventListener(MouseEvent.MOUSE_DOWN,onScrollDown);
            var track:Shape=new Shape();track.graphics.beginFill(accent,0.12);track.graphics.drawRoundRect(4,0,1,height,1,1);track.graphics.endFill();bar.addChild(track);
            var thumb:Shape=new Shape();thumb.name="thumb";bar.addChild(thumb);parent.addChild(bar);return bar;
        }

        private function updateScrollbar(bar:Sprite,total:Number,visible:Number,offset:Number,kind:String):void {
            if(!bar)return;
            var thumb:Shape=Shape(bar.getChildByName("thumb")),maxScroll:Number=Math.max(0,total-visible);
            bar.visible=maxScroll>0;
            if(screen==kind)setScrollMode(bar.visible&&!overlay?kind:"");
            if(!bar.visible)return;
            var railHeight:Number=kind=="main"?LIST_H:kind=="details"?INVENTORY_ROWS*INVENTORY_STEP:TARGET_LIST_H;
            var thumbHeight:Number=Math.max(18,railHeight*visible/total);
            thumb.graphics.clear();
            thumb.graphics.beginFill(accent,0.34);
            thumb.graphics.drawRoundRect(3.5,0,2,thumbHeight,2,2);
            thumb.graphics.endFill();
            thumb.y=(railHeight-thumbHeight)*offset/maxScroll;
        }

        private function setScrollMode(value:String):void {
            if(scrollMode==value)return;scrollMode=value;
            if(BGSCodeObj&&BGSCodeObj.ScrollMode is Function)BGSCodeObj.ScrollMode(value!="");
        }

        private function buildDetailsPage():void {
            drawHeader(detailPage,"BAY DETAILS",false);
            var card:Shape=new Shape();card.graphics.beginFill(accent,0.085);card.graphics.drawRoundRect(CONTENT_X,102,CONTENT_W,58,6,6);card.graphics.endFill();
            card.graphics.lineStyle(1,accent,0.20);card.graphics.drawRoundRect(CONTENT_X,102,CONTENT_W,58,6,6);detailPage.addChild(card);
            makeText(detailPage,"BAY",CONTENT_X+9,109,35,12,8,accent,true);
            makeText(detailPage,"STATUS",CONTENT_X+190,109,62,12,8,MUTED,true,"right");
            detailName=makeText(detailPage,"",CONTENT_X+9,126,177,24,14,IVORY,true);
            detailName.mouseEnabled=true;detailName.selectable=false;
            detailName.addEventListener(MouseEvent.CLICK,function(event:MouseEvent):void {event.stopPropagation();setDevice(1);beginRename();});
            detailState=makeText(detailPage,"",CONTENT_X+188,128,65,18,10,accent,false,"right");
            makeText(detailPage,"FRAME INVENTORY",CONTENT_X,168,CONTENT_W,19,11,accent,true,"center");
            for(var i:int=0;i<INVENTORY_ROWS;i++) {
                var y:Number=191+i*INVENTORY_STEP,row:Shape=new Shape();
                row.graphics.beginFill(accent,0.055);row.graphics.drawRoundRect(CONTENT_X,y,CONTENT_W,28,5,5);row.graphics.endFill();
                detailPage.addChild(row);
                detailParts.push({row:row,label:makeText(detailPage,"",CONTENT_X+9,y+5,CONTENT_W-28,20,13,IVORY,false)});
            }
            inventoryScroll=makeScrollbar(detailPage,321,191,INVENTORY_ROWS*INVENTORY_STEP,"details");
            inventoryScroll.visible=false;
            detailStatus=makeText(detailPage,"",CONTENT_X,FOOTER_Y+28,CONTENT_W,15,8,MUTED,false);
            detailFooter=new Sprite();detailPage.addChild(detailFooter);drawDetailFooter();
        }

        private function buildNearbyPage():void {
            drawHeader(nearbyPage,"NEARBY TARGETS",false);
            var info:Shape=new Shape();info.graphics.beginFill(accent,0.075);info.graphics.drawRect(CONTENT_X,101,CONTENT_W,29);info.graphics.endFill();
            info.graphics.beginFill(accent,0.86);info.graphics.drawRect(CONTENT_X,101,2,29);info.graphics.endFill();nearbyPage.addChild(info);
            makeText(nearbyPage,"Select a frame to align the camera",CONTENT_X+9,108,CONTENT_W-16,17,11,MUTED,false);
            nearbyStatus=makeText(nearbyPage,"Scanning visible power armor…",CONTENT_X,137,CONTENT_W,18,10,MUTED,false);
            targetViewport=new Sprite();targetViewport.x=CONTENT_X;targetViewport.y=160;
            nearbyPage.addChild(targetViewport);
            targetLayer=new Sprite();targetViewport.addChild(targetLayer);
            targetScroll=makeScrollbar(nearbyPage,321,160,TARGET_LIST_H,"nearby");
            nearbyFooter=new Sprite();nearbyPage.addChild(nearbyFooter);drawNearbyFooter();
        }

        private function drawTargetRows():void {
            if(!targetLayer||!snapshot)return;
            seenScan=Number(snapshot.targetScan);
            clearChildren(targetLayer);targetRows=[];
            var entries:Array=snapshot.candidates is Array?snapshot.candidates as Array:[];
            targetIndex=-1;
            for(var i:int=0;i<entries.length;i++)makeTargetRow(entries[i],i);
            if(targetRows.length) {
                var initial:int=0;
                for(i=0;i<entries.length;i++)if(Number(entries[i].id)==Number(snapshot.manualTarget))initial=i;
                targetIndex=-1;focusTarget(initial);
            }
        }

        private function makeTargetRow(entry:Object,index:int):void {
            var row:Sprite=new Sprite();row.y=index*38;row.buttonMode=true;row.mouseChildren=false;
            var bg:Shape=new Shape();row.addChild(bg);
            var name:TextField=makeText(row,"",8,7,182,18,14,IVORY,true);name.text=entry.name?String(entry.name):localText("Power Armor");
            var distance:TextField=makeText(row,Number(entry.meters).toFixed(1)+" m",190,7,58,18,12,accent,false,"right");
            row.name="target-"+index;row.addEventListener(MouseEvent.CLICK,onTargetRowClick);
            targetRows.push({view:row,bg:bg,name:name,distance:distance,id:Number(entry.id),index:index});
            targetLayer.addChild(row);
        }

        private function onTargetRowClick(event:MouseEvent):void {
            if(!picking || screen!="nearby" || overlay || dragging!="" || committingTarget!=0 || !snapshot)return;
            var row:Sprite=event.currentTarget as Sprite;
            var index:int=int(row.name.substr(7));
            if(index<0 || index>=targetRows.length || targetRows[index].view!=row ||
                seenScan!=Number(snapshot.targetScan))return;
            setDevice(1);
            clickTarget=Number(targetRows[index].id);clickScan=seenScan;clickTime=getTimer();
            if(index!=targetIndex)focusTarget(index);
            else if(Number(snapshot.focusTarget)!=clickTarget && BGSCodeObj && BGSCodeObj.FocusTarget is Function)
                BGSCodeObj.FocusTarget(seenScan,clickTarget);
            confirmClickedTarget();
        }

        private function confirmClickedTarget():void {
            if(!clickTarget)return;
            if(!picking || screen!="nearby" || overlay || !snapshot || committingTarget!=0 ||
                clickScan!=seenScan || clickScan!=Number(snapshot.targetScan) ||
                targetIndex<0 || targetIndex>=targetRows.length || Number(targetRows[targetIndex].id)!=clickTarget ||
                getTimer()-clickTime>2000) {
                clickTarget=0;return;
            }
            // A mouse click can arrive before the game thread acknowledges hover.
            if(Number(snapshot.focusTarget)!=clickTarget)return;
            clickTarget=0;
            useTarget();
        }

        private function updateTargetRows():void {
            for(var i:int=0;i<targetRows.length;i++) {
                var item:Object=targetRows[i],active:Boolean=i==targetIndex;
                item.bg.graphics.clear();item.bg.graphics.beginFill(accent,active?0.16:0.05);
                item.bg.graphics.drawRoundRect(0,0,CONTENT_W-5,31,5,5);item.bg.graphics.endFill();
                item.bg.graphics.lineStyle(1,accent,active?0.66:0.14);item.bg.graphics.drawRoundRect(0,0,CONTENT_W-5,31,5,5);
                item.view.alpha=targetIndex<0||active?1:0.65;
            }
        }

        private function renderNearby():void {
            if(!snapshot)return;
            var entries:Array=snapshot.candidates is Array?snapshot.candidates as Array:[];
            nearbyStatus.text=localText(entries.length?String(snapshot.focusTarget?"Camera aligning with selected frame":"Select a frame; camera turns to it"):
                String(snapshot.targetScanMessage||"No visible power armor in range."));
            updateTargetRows();setTargetScroll(targetOffset);drawNearbyFooter();
        }

        private function buildDetailData():void {
            if(!snapshot||!slots||!slots[selected])return;
            var slot:Object=slots[selected];fit(detailName,displaySlotName(slot),14,10,"",false);
            detailState.text=localText(statusText(slot));detailState.textColor=Number(slot.state)==0?MUTED:(Number(slot.number)==1?boundColor:accent);
            var current:Boolean=Number(snapshot.detailSlot)==selected+1;
            var items:Array=current&&snapshot.inventory is Array?snapshot.inventory:[];
            inventoryMaxOffset=Math.max(0,items.length-INVENTORY_ROWS);
            inventoryOffset=Math.max(0,Math.min(inventoryMaxOffset,inventoryOffset));
            updateScrollbar(inventoryScroll,items.length,INVENTORY_ROWS,inventoryOffset,"details");
            var empty:String=Number(slot.frameID)==0?"Empty bay":!current?"Loading…":
                !snapshot.inventoryAvailable?"Frame unavailable":"No items in frame";
            for(var i:int=0;i<detailParts.length;i++) {
                var idx:int=inventoryOffset+i, entry:Object=detailParts[i];
                var field:TextField=entry.label as TextField;
                entry.row.visible=field.visible=idx<items.length || (i==0&&!items.length);
                fit(field,idx<items.length?String(items[idx]):(i==0?empty:""),13,9,"",idx>=items.length);
            }
            detailStatus.text=localText(message);drawDetailFooter();
        }

        private function buildMainData():void {
            if(!snapshot||!slots)return;
            pageText.text=(int(selected/10)+1)+" / 5";
            fit(targetName,displayTargetName(),12,12,"",false);
            var distance:Number=Number(snapshot.targetDistance);targetDistance.text=isNaN(distance)||distance<=0?"—":distance.toFixed(1)+" m";
            var d:Number=Math.sqrt(Math.pow(accentR*255-101,2)+Math.pow(accentG*255-231,2)+Math.pow(accentB*255-255,2));
            boundColor=d<145?BOUND_AMBER:BOUND_CYAN;
            for(var i:int=0;i<10;i++) {
                var entry:Object=slots[int(selected/10)*10+i],item:Object=rows[i];
                var selectedRow:Boolean=selected%10==i,bound:Boolean=Number(entry.number)==1&&Number(entry.state)!=0;
                var stored:Boolean=Number(entry.state)==1;
                var stateColor:uint=bound?boundColor:stored?0x85DFCA:Number(entry.state)==3?BOUND_AMBER:MUTED;
                var row:Sprite=item.view,color:uint=bound||stored?stateColor:accent;
                var height:Number=rowHeight(),fontSize:Number=bayFontSize(),fieldHeight:Number=Math.max(17,fontSize+4);
                item.number.y=(height-fieldHeight)/2;item.number.height=fieldHeight;
                item.name.y=(height-fieldHeight)/2;item.name.height=fieldHeight;item.state.y=(height-fieldHeight)/2;item.state.height=fieldHeight;
                item.icon.y=(height-15)/2;
                var outline:uint=selectedRow?IVORY:(bound?boundColor:accent);
                var outlineAlpha:Number=selectedRow?0.68:(bound?0.42:0.13);
                row.graphics.clear();row.graphics.beginFill(color,(bound||stored)?0.16:(selectedRow?0.09:0.045));
                row.graphics.drawRoundRect(0,0,CONTENT_W-5,height,5,5);row.graphics.endFill();
                row.graphics.lineStyle(1,outline,outlineAlpha);
                row.graphics.drawRoundRect(0,0,CONTENT_W-5,height,5,5);
                fit(item.number,Number(entry.number)<10?"0"+entry.number:String(entry.number),fontSize,Math.max(8,fontSize-3));
                item.number.textColor=stateColor;
                fit(item.name,displaySlotName(entry),fontSize,Math.max(8,fontSize-3),"",false);
                item.name.textColor=stateColor;
                if(stored || bound || selectedRow){
                    var nameStyle:TextFormat=item.name.getTextFormat();nameStyle.bold=true;item.name.setTextFormat(nameStyle);
                } else {
                    var normalStyle:TextFormat=item.name.getTextFormat();normalStyle.bold=false;item.name.setTextFormat(normalStyle);
                }
                item.state.text=entry.busy?"Busy":statusText(entry);
                fit(item.state,entry.busy?"Busy":statusText(entry),fontSize-1,Math.max(7,fontSize-3));
                var statusColor:uint=stored&&!entry.busy?0xB5FFE7:stateColor;
                item.state.textColor=statusColor;
                var stateStyle:TextFormat=item.state.getTextFormat();
                stateStyle.font=stored&&!entry.busy?"$MAIN_Font_Bold":"$MAIN_Font";
                stateStyle.bold=stored&&!entry.busy;item.state.setTextFormat(stateStyle);
                drawStateIcon(item.icon,statusText(entry),statusColor);
            }
            setMainScroll(mainOffset);
            mainStatus.text=localText(message);mainStatus.visible=message.length>0;drawMainFooter();
        }

        private function drawStateIcon(icon:Sprite,state:String,color:uint):void {
            var g:*=icon.graphics;g.clear();g.lineStyle(1.5,color,0.92);
            if(state=="Deployed") {
                g.moveTo(7,1);g.lineTo(7,7);g.moveTo(3,3);g.curveTo(-1,8,3,13);g.curveTo(7,17,12,13);g.curveTo(16,8,11,3);
            } else if(state=="Stored") {
                g.beginFill(color,0.22);g.drawRoundRect(0,1,14,14,3,3);g.endFill();
                g.moveTo(3,8);g.lineTo(6,11);g.lineTo(11,5);
            } else {
                g.moveTo(7,1);g.lineTo(13,4.5);g.lineTo(7,8);g.lineTo(1,4.5);g.lineTo(7,1);
                g.moveTo(1,4.5);g.lineTo(1,11);g.lineTo(7,15);g.lineTo(13,11);g.lineTo(13,4.5);
            }
        }

        private function displayTargetName():String {
            if (!snapshot || !Number(snapshot.targetID)) return localText("No power armor captured");
            return snapshot.targetName?String(snapshot.targetName):localText("Power Armor");
        }
        private function displaySlotName(slot:Object):String {
            var name:String=String(slot.name||"");if(Number(slot.state)==1 && (!name.length || name=="Empty Bay"))return localText("BAY")+" "+(Number(slot.number)<10?"0":"")+slot.number;
            return /^(Empty Bay|Primary Power Armor|Combat Reserve|Collection|Mission Reserve)$/.test(name)?localText(name):name.length?name:localText("Empty Bay");
        }
        private function statusText(slot:Object):String {
            if(slot.busy)return "Busy";
            if(Number(slot.state)==0)return "Empty";
            if(Number(slot.state)==1)return "Stored";
            if(Number(slot.state)==2)return "Deployed";
            if(Number(slot.state)==3)return "Protected";
            return String(slot.status||"Unknown");
        }
        private function renderMain():void {if(snapshot&&slots)buildMainData();}

        public function RefreshScale():void {
            renderMain();
            if(screen=="details")buildDetailData();
            else if(screen=="nearby")renderNearby();
        }

        public function UpdateTargetDistance(meters:Number):void {
            if(targetDistance)targetDistance.text=isFinite(meters)&&meters>0?meters.toFixed(1)+" m":"—";
        }

        private function drawMainFooter():void {
            clearChildren(mainFooter);mainFooter.graphics.clear();
            mainFooter.graphics.lineStyle(1,accent,0.36);mainFooter.graphics.moveTo(CONTENT_X,FOOTER_Y);mainFooter.graphics.lineTo(CONTENT_X+CONTENT_W,FOOTER_Y);
            if(!slots||!slots[selected])return;
            if(snapshot.cancelDeploymentRequest){
                drawHints(mainFooter,[{pc:"Q",pad:"Y",label:"CANCEL DEPLOYMENT",fn:cancelDeployment},
                    {pc:"ESC",pad:"B",label:"CLOSE",fn:close}],FOOTER_Y+1);
                return;
            }
            var slot:Object=slots[selected],state:int=int(slot.state),items:Array=[];
            items.push({pc:"E",pad:"A",label:state==1?"DEPLOY":state==2?"RECALL":state==3?"RECOVER":"STORE",fn:mainAction});
            items.push({pc:"R",pad:"X",label:"DETAILS",fn:openDetails});
            items.push({pc:"T",pad:"RB",label:"NEARBY",fn:openTargets});
            var primary:Boolean=Number(slot.number)==1;
            items.push({pc:"Q",pad:"Y",label:primary?(state==0?"BIND":"UNBIND"):"RENAME",
                fn:mainFourthAction});
            drawHints(mainFooter,items,FOOTER_Y+1);
        }

        private function drawDetailFooter():void {
            clearChildren(detailFooter);detailFooter.graphics.clear();
            detailFooter.graphics.lineStyle(1,accent,0.36);detailFooter.graphics.moveTo(CONTENT_X,FOOTER_Y);detailFooter.graphics.lineTo(CONTENT_X+CONTENT_W,FOOTER_Y);
            var items:Array=[];
            if(slots&&slots[selected]&&slots[selected].canRename)items.push({pc:"R",pad:"X",label:"RENAME",fn:beginRename});
            items.push({pc:"ESC",pad:"B",label:"BACK",fn:showMain});
            drawHints(detailFooter,items,FOOTER_Y+1);
        }

        private function drawNearbyFooter():void {
            clearChildren(nearbyFooter);nearbyFooter.graphics.clear();
            nearbyFooter.graphics.lineStyle(1,accent,0.36);nearbyFooter.graphics.moveTo(CONTENT_X,FOOTER_Y);nearbyFooter.graphics.lineTo(CONTENT_X+CONTENT_W,FOOTER_Y);
            var items:Array=[];
            if(targetRows.length)items.push({pc:"E",pad:"A",label:"USE TARGET",fn:useTarget});
            items.push({pc:"ESC",pad:"B",label:"BACK",fn:function():void {closeNearby();}});
            drawHints(nearbyFooter,items,FOOTER_Y+1);
        }

        private function drawHints(parent:Sprite,items:Array,y:Number):void {
            var col:Number=CONTENT_W/items.length;
            for(var i:int=0;i<items.length;i++)addHint(parent,items[i],CONTENT_X+i*col,y,col);
        }

        private function addHint(parent:Sprite,desc:Object,x:Number,y:Number,width:Number):void {
            var action:Function=desc.fn,key:String=device==2?desc.pad:desc.pc;
            var hint:Sprite=new Sprite();hint.x=x+2;hint.y=y;hint.buttonMode=true;hint.focusRect=false;hint.tabEnabled=false;
            // Include the label and the gap beside the key in the same hit area.
            hint.graphics.beginFill(0xFFFFFF,0.001);
            hint.graphics.drawRect(0,0,width-4,25);hint.graphics.endFill();
            var keyW:Number=Math.max(21,key.length*6+8);
            var hintColor:uint=accent;
            hint.graphics.beginFill(hintColor,0.065);hint.graphics.lineStyle(1,hintColor,0.62);
            hint.graphics.drawRoundRect(0,4,keyW,17,4,4);hint.graphics.endFill();
            makeText(hint,key,0,5,keyW,18,10,hintColor,true,"center");
            var label:TextField=makeText(hint,desc.label,keyW+4,5,width-keyW-9,18,10,hintColor,true);
            fit(label,desc.label,10,8);
            hint.addEventListener(MouseEvent.CLICK,function(event:MouseEvent):void {setDevice(1);action();});
            parent.addChild(hint);
            attachButtonHover(hint,width-4,25);
        }

        private function panelScale():Number{return Math.max(0.01,Math.abs(scaleY));}
        private function rowHeight():Number{return Math.max(ROW_H,18/panelScale());}
        private function rowGap():Number{return Math.max(ROW_GAP,1/panelScale());}
        private function rowStep():Number{return rowHeight()+rowGap();}
        private function bayFontSize():Number{return Math.max(14.5,10/panelScale());}
        private function visibleRows(height:Number,gap:Number,viewport:Number):int {
            return Math.max(1,Math.floor((viewport+gap)/(height+gap)));
        }

        private function layoutRows(items:Array,offset:Number,step:Number,capacity:int):Number {
            // Submit only visible rows to Scaleform. A scrollRect can render a red fill.
            var start:int=Math.max(0,Math.min(items.length-capacity,Math.round(offset/step)));
            for(var i:int=0;i<items.length;i++) {
                items[i].view.visible=i>=start && i<start+capacity;
                items[i].view.y=(i-start)*step;
            }
            return start*step;
        }

        private function mainMaxScroll():Number {
            return Math.max(0,rows.length-visibleRows(rowHeight(),rowGap(),LIST_H))*rowStep();
        }
        private function targetMaxScroll():Number {
            return Math.max(0,targetRows.length-visibleRows(TARGET_ROW_H,TARGET_STEP-TARGET_ROW_H,TARGET_LIST_H))*TARGET_STEP;
        }
        private function setMainScroll(value:Number):void {
            var step:Number=rowStep();
            var capacity:int=visibleRows(rowHeight(),rowGap(),LIST_H);
            mainOffset=layoutRows(rows,value,step,capacity);
            updateScrollbar(mainScroll,rows.length*step,capacity*step,mainOffset,"main");
        }
        private function setTargetScroll(value:Number):void {
            var capacity:int=visibleRows(TARGET_ROW_H,TARGET_STEP-TARGET_ROW_H,TARGET_LIST_H);
            targetOffset=layoutRows(targetRows,value,TARGET_STEP,capacity);
            updateScrollbar(targetScroll,targetRows.length*TARGET_STEP,capacity*TARGET_STEP,targetOffset,"nearby");
        }
        private function ensureSelectionVisible():void {
            var step:Number=rowStep(), top:Number=(selected%10)*step;
            var last:Number=mainOffset+(visibleRows(rowHeight(),rowGap(),LIST_H)-1)*step;
            if(top<mainOffset)mainOffset=top;
            else if(top>last)mainOffset+=top-last;
        }
        private function ensureTargetVisible():void {
            if(targetIndex<0)return;
            var top:Number=targetIndex*TARGET_STEP;
            var last:Number=targetOffset+(visibleRows(TARGET_ROW_H,TARGET_STEP-TARGET_ROW_H,TARGET_LIST_H)-1)*TARGET_STEP;
            if(top<targetOffset)targetOffset=top;
            else if(top>last)targetOffset+=top-last;
        }

        private function onMouseWheel(event:MouseEvent):void {
            setDevice(1);if(overlay||event.delta==0)return;
            var sign:Number=event.delta>0?-1:1,magnitude:Number=Math.max(1,Math.abs(event.delta));
            if(screen=="main")setMainScroll(mainOffset+sign*rowStep()*magnitude);
            else if(screen=="nearby")setTargetScroll(targetOffset+sign*38*magnitude);
            else if(screen=="details")setInventoryOffset(inventoryOffset+sign);
        }

        private var lastPointerX:Number=NaN, lastPointerY:Number=NaN;
        private function onMouseMove(event:MouseEvent):void {
            if (event.stageX==lastPointerX && event.stageY==lastPointerY) return;
            lastPointerX=event.stageX;
            lastPointerY=event.stageY;
            if (dragging!="" || overlay || editing) return;
            setDevice(1);
            var hit:DisplayObject=event.target as DisplayObject;
            while (hit && hit!=this) {
                if (screen=="main" && hit.parent==rowsLayer && hit.name.indexOf("bay-")==0) {
                    choose(int(selected/10)*10+int(hit.name.substr(4)),false);
                    return;
                }
                if (screen=="nearby" && hit.name.indexOf("target-")==0 && committingTarget==0) {
                    var index:int=int(hit.name.substr(7));
                    if (index!=targetIndex) focusTarget(index);
                    return;
                }
                hit=hit.parent;
            }
        }
        private function onScrollDown(event:MouseEvent):void {
            var bar:Sprite=event.currentTarget as Sprite;if(!bar||!bar.visible)return;
            setDevice(1);dragging=bar.name=="mainScroll"?"main":bar.name=="detailsScroll"?"details":"nearby";
            var thumb:Shape=Shape(bar.getChildByName("thumb")),p:Point=bar.globalToLocal(new Point(event.stageX,event.stageY));
            dragOffset=p.y-thumb.y;
            if(p.y<thumb.y||p.y>thumb.y+thumb.height){dragOffset=thumb.height/2;dragScrollTo(bar,p.y-dragOffset);}
            if(stage){stage.addEventListener(MouseEvent.MOUSE_MOVE,onScrollMove);stage.addEventListener(MouseEvent.MOUSE_UP,onScrollUp);}
            event.stopPropagation();
        }
        private function onScrollMove(event:MouseEvent):void {
            if(!dragging)return;var bar:Sprite=dragging=="main"?mainScroll:dragging=="details"?inventoryScroll:targetScroll;if(!bar)return;
            var p:Point=bar.globalToLocal(new Point(event.stageX,event.stageY));dragScrollTo(bar,p.y-dragOffset);
        }
        private function onScrollUp(event:MouseEvent):void {
            dragging="";if(stage){stage.removeEventListener(MouseEvent.MOUSE_MOVE,onScrollMove);stage.removeEventListener(MouseEvent.MOUSE_UP,onScrollUp);}
        }
        private function dragScrollTo(bar:Sprite,y:Number):void {
            var thumb:Shape=Shape(bar.getChildByName("thumb")),travel:Number=bar.height-thumb.height;if(travel<=0)return;
            var ratio:Number=Math.max(0,Math.min(travel,y))/travel;
            if(bar.name=="mainScroll")setMainScroll(ratio*mainMaxScroll());
            else if(bar.name=="detailsScroll")setInventoryOffset(Math.round(ratio*inventoryMaxOffset));
            else setTargetScroll(ratio*targetMaxScroll());
        }

        private function setInventoryOffset(offset:int):void {
            inventoryOffset=offset;buildDetailData();
        }

        private function setDevice(source:int):void {
            if(source==2)clearButtonHover();
            var next:int=source==2?2:1;if(device==next)return;device=next;
            drawMainFooter();drawDetailFooter();drawNearbyFooter();
            if(editing&&overlay){drawRenameFooter();paintPalette();}
            else if(overlay&&modalHints.length)drawModalFooter(modalHints);
        }

        private function rememberPage(page:int):void {
            if(BGSCodeObj&&BGSCodeObj.RememberPage is Function)BGSCodeObj.RememberPage(page);
        }
        private function openDetails():void {
            if(screen!="main"||!slots)return;
            if(BGSCodeObj&&BGSCodeObj.Select is Function)BGSCodeObj.Select(selected+1);
            inventoryOffset=0;rememberPage(1);screen="details";mainPage.visible=false;nearbyPage.visible=false;detailPage.visible=true;
            layoutTitleArt();
            setScrollMode("");buildDetailData();
        }
        private function showMain():void {
            rememberPage(0);screen="main";mainPage.visible=true;detailPage.visible=false;nearbyPage.visible=false;
            layoutTitleArt();
            renderMain();setScrollMode(mainScroll.visible?"main":"");
        }
        private function openTargets():void {
            if(!snapshot||screen!="main"||!BGSCodeObj||!(BGSCodeObj.ScanTargets is Function))return;
            clickTarget=0;targetRows=[];picking=true;seenScan=Number(snapshot.targetScan);targetIndex=-1;targetOffset=0;
            rememberPage(2);clearChildren(targetLayer);screen="nearby";mainPage.visible=false;detailPage.visible=false;nearbyPage.visible=true;
            layoutTitleArt();
            renderNearby();nearbyStatus.text=localText("Scanning visible power armor…");BGSCodeObj.ScanTargets();
        }
        private function closeNearby(cancel:Boolean=true):void {
            if(cancel&&picking&&BGSCodeObj&&BGSCodeObj.FinishTarget is Function)BGSCodeObj.FinishTarget(seenScan,0);
            clickTarget=0;picking=false;committingTarget=0;targetIndex=-1;targetOffset=0;showMain();
        }
        private function focusTarget(index:int):void {
            if(index==targetIndex||!targetRows.length||committingTarget!=0)return;
            if(clickTarget && Number(targetRows[index].id)!=clickTarget)clickTarget=0;
            targetIndex=index;updateTargetRows();ensureTargetVisible();
            if(BGSCodeObj&&BGSCodeObj.FocusTarget is Function)BGSCodeObj.FocusTarget(seenScan,targetRows[index].id);
            renderNearby();
        }
        private function useTarget():void {
            if(targetIndex<0||committingTarget!=0||!snapshot||Number(snapshot.focusTarget)!=Number(targetRows[targetIndex].id))return;
            if(!BGSCodeObj || !(BGSCodeObj.FinishTarget is Function))return;
            clickTarget=0;committingTarget=Number(targetRows[targetIndex].id);
            if(BGSCodeObj&&BGSCodeObj.FinishTarget is Function)BGSCodeObj.FinishTarget(seenScan,committingTarget);
        }
        private function mainAction():void {
            if(!snapshot||!slots||snapshot.protectedData||snapshot.probeOnly)return;
            if(!snapshot.ready){ShowMessage("Wait for the warehouse to finish loading.");return;}
            if(snapshot.busy){ShowMessage("Wait for the current operation to finish.");return;}
            var state:int=int(slots[selected].state);confirm(state==1?2:state==2?3:state==3?6:1);
        }
        private function primaryBindingBlock():String {
            if(!snapshot.ready)return "Wait for the warehouse to finish loading.";
            if(snapshot.protectedData||snapshot.probeOnly)return "Primary binding is unavailable while the warehouse is read-only.";
            if(snapshot.busy)return "Wait for the current operation to finish.";
            var state:int=int(slots[0].state);
            if(state==3 && Number(slots[0].frameID)==0)return "Check / restore the primary bay first.";

            if(state==1)return "Deploy the primary armor before unbinding.";
            if(state==0&&Number(snapshot.targetID)==0)return "Select a power armor frame to bind.";
            return "";
        }
        private function renameBlock():String {
            if(snapshot.probeOnly||!slots[selected].canRename)return "This bay cannot be renamed right now.";
            if(slots[selected].busy)return "Wait for the current operation to finish.";
            return "";
        }
        private function mainFourthAction():void {
            var primary:Boolean=Number(slots[selected].number)==1;
            var blocked:String=primary?primaryBindingBlock():renameBlock();
            if(blocked.length){
                createModal(primary?(Number(slots[0].state)==0?"BIND":"UNBIND"):"RENAME",blocked,false);
                noticeOpen=true;
                drawModalFooter([{pc:"E",pad:"A",label:"CONFIRM",fn:endOverlay}]);
                return;
            }
            if(primary)confirm(Number(slots[0].state)==0?4:5);
            else beginRename();
        }

        private function confirm(action:int):void {
            if(!slots||overlay||!snapshot.ready||snapshot.busy||snapshot.protectedData)return;
            confirmedAction=action;confirmedSlot=selected+1;
            confirmedRevision=Number(slots[selected].revision);confirmedSession=Number(snapshot.session);pending=false;
            if(BGSCodeObj&&BGSCodeObj.TargetLock is Function)BGSCodeObj.TargetLock(true);
            var names:Array=["","STORE POWER ARMOR","DEPLOY STORED ARMOR","RECALL PRIMARY ARMOR","BIND PRIMARY BAY","UNBIND PRIMARY BAY","CHECK / RESTORE"];
            var body:String="#"+(confirmedSlot<10?"0"+confirmedSlot:confirmedSlot);
            if(action==1||action==4)body+="\n"+displayTargetName();
            createModal(names[action],body,false);
            var chosenName:TextField=makeText(overlay,"",60,280,245,24,15,IVORY,true);
            fit(chosenName,displaySlotName(slots[selected]),15,12,"",false);
            if(snapshot.confirmRoutine===false && (action==1 || action==2 || action==3)) {
                submitAction();
                return;
            }
            drawModalFooter([{pc:"E",pad:"A",label:"CONFIRM",fn:submitAction},{pc:"ESC",pad:"B",label:"CANCEL",fn:cancelConfirmation}]);
        }
        private function beginRename():void {
            if(!slots||!slots[selected]||overlay||snapshot.busy||!slots[selected].canRename||slots[selected].busy||snapshot.probeOnly)return;
            editing=true;editSlot=selected;draft=String(slots[selected].name||"");if(draft=="Empty Bay")draft="";paletteIndex=0;paletteHover=-1;paletteUpper=false;
            createModal("RENAME BAY","Enter a name for this storage bay.",true);
            makeText(overlay,String(editSlot+1),255,156,47,24,14,accent,true,"right");
            var editorBox:Shape=new Shape();
            editorBox.graphics.beginFill(0x091319);editorBox.graphics.lineStyle(1,accent,0.8);
            editorBox.graphics.drawRect(58,224,249,34);editorBox.graphics.endFill();overlay.addChild(editorBox);
            renameSelection=new Shape();
            overlay.addChild(renameSelection);
            editor=makeText(overlay,"",63,231,239,22,14,IVORY,true);editor.text=draft;
            editor.selectable=true;editor.mouseEnabled=true;
            editor.type=TextFieldType.INPUT;editor.maxChars=48;
            editor.addEventListener(Event.ENTER_FRAME,paintRenameSelection);
            editor.addEventListener(TextEvent.TEXT_INPUT,blockDefaultRenameText);
            editor.addEventListener(KeyboardEvent.KEY_DOWN,blockDefaultRenameKey);
            if(stage)stage.focus=editor;
            editor.setSelection(editor.length,editor.length);
            paletteBegin=paletteEnd=editor.length;
            editor.addEventListener(MouseEvent.MOUSE_UP,cacheRenameSelection);
            editor.addEventListener(FocusEvent.FOCUS_OUT,onRenameFocusOut);
            if(BGSCodeObj.EditFocus is Function)BGSCodeObj.EditFocus(true);
            palette="abcdefghijklmnopqrstuvwxyz0123456789-_./".split("");palette.push("Aa"," ","DEL");paletteCells=[];paletteLabels=[];
            for(var i:int=0;i<palette.length;i++)makePaletteCell(i);
            drawRenameFooter();
            paintPalette();
        }

        private function makePaletteCell(index:int):void {
            var cell:Sprite=new Sprite();cell.x=index<40?58+(index%8)*31:index==40?58:index==41?111:257;cell.y=index<40?265+int(index/8)*24:386;cell.buttonMode=true;
            var label:TextField=makeText(cell,palette[index]==" "?"·":String(palette[index]),0,3,index<40?27:index==41?142:48,14,index<40?9:11,IVORY,true,"center");
            cell.tabEnabled=false;cell.focusRect=false;
            cell.addEventListener(MouseEvent.MOUSE_DOWN,rememberPaletteCaret);
            cell.name="palette-"+index;cell.addEventListener(MouseEvent.CLICK,onPaletteClick);
            cell.addEventListener(MouseEvent.ROLL_OVER,onPaletteHover);
            cell.addEventListener(MouseEvent.ROLL_OUT,onPaletteHover);
            paletteCells.push(cell);paletteLabels.push(label);overlay.addChild(cell);drawPaletteCell(index);
        }

        private var paletteBegin:int=0,paletteEnd:int=0;
        private var paletteUpper:Boolean=false;
        private var paletteHover:int=-1;
        private function cacheRenameSelection(event:MouseEvent=null):void {
            if(!editor)return;
            paletteBegin=editor.selectionBeginIndex;paletteEnd=editor.selectionEndIndex;
        }
        private function onRenameFocusOut(event:FocusEvent):void {
            if(!editor)return;
            if(editor.selectionBeginIndex!=0 || editor.selectionEndIndex!=0)cacheRenameSelection();
        }
        private function drawRenameFooter():void {
            var save:Object={pc:"ENTER",pad:"X",label:"SAVE",fn:submitRename};
            var back:Object={pc:"TAB",pad:"B",label:"BACK",fn:endOverlay};
            drawModalFooter(device==2?[
                {pad:"A",label:"INPUT",fn:activatePalette},
                {pad:"Y",label:"DEL",fn:function():void{removeCharacter();}},save,back
            ]:[save,back]);
        }
        private function activatePalette():void {
            if(palette[paletteIndex]=="Aa")paletteUpper=!paletteUpper;
            else if(palette[paletteIndex]=="DEL"){
                if(stage&&editor)stage.focus=editor;
                editor.setSelection(paletteBegin,paletteEnd);
                removeCharacter();
            } else {
                var value:String=String(palette[paletteIndex]);
                if(stage&&editor)stage.focus=editor;
                replaceRenameText(paletteBegin,paletteEnd,paletteUpper?value.toUpperCase():value);
            }
            paintPalette();
        }
        private function rememberPaletteCaret(event:MouseEvent):void {
            if(!editor)return;
            if(stage&&stage.focus==editor)cacheRenameSelection();
            event.preventDefault();
        }
        private function onPaletteClick(event:MouseEvent):void {
            setDevice(1);var cell:Sprite=event.currentTarget as Sprite;
            paletteIndex=int(cell.name.substr(8));
            activatePalette();
        }

        private function onPaletteHover(event:MouseEvent):void {
            paletteHover=event.type==MouseEvent.ROLL_OVER?int(Sprite(event.currentTarget).name.substr(8)):-1;
            paintPalette();
        }

        private function drawPaletteCell(index:int):void {
            var cell:Sprite=paletteCells[index] as Sprite,selectedCell:Boolean=index==(device==2?paletteIndex:paletteHover);
            cell.graphics.clear();var caseKey:Boolean=index==40;
            cell.graphics.beginFill(selectedCell||caseKey?accent:0x10191F,caseKey?(paletteUpper?0.85:0.25):selectedCell?0.22:0.06);
            cell.graphics.lineStyle(1,accent,selectedCell||caseKey?0.9:0.24);cell.graphics.drawRoundRect(0,0,index<40?27:index==41?142:48,20,3,3);cell.graphics.endFill();
            var keyLabel:TextField=TextField(paletteLabels[index]);
            var value:String=String(palette[index]);
            keyLabel.text=value==" "?localText("SPACE"):value=="DEL"?localText("DEL"):value=="Aa"?value:paletteUpper?value.toUpperCase():value;
            keyLabel.textColor=caseKey&&paletteUpper?0x091319:selectedCell&&!caseKey?accent:IVORY;
        }

        private function paintPalette():void {for(var i:int=0;i<paletteCells.length;i++)drawPaletteCell(i);}
        private function blockDefaultRenameText(event:TextEvent):void {
            if(editing)event.preventDefault();
        }
        private function blockDefaultRenameKey(event:KeyboardEvent):void {
            if(editing&&!event.ctrlKey&&[8,9,13,35,36,37,39,46].indexOf(event.keyCode)>=0)event.preventDefault();
        }
        private function splitsPair(text:String,index:int):Boolean {
            return index>0 && index<text.length && text.charCodeAt(index-1)>=0xD800 &&
                text.charCodeAt(index-1)<=0xDBFF && text.charCodeAt(index)>=0xDC00 && text.charCodeAt(index)<=0xDFFF;
        }
        // Keep the real TextField in charge of editing. Draw behind it so dragging
        // and clipboard actions use the same selection, even with a dark GFx skin.
        private function paintRenameSelection(event:Event=null):void {
            if(!editor || !renameSelection)return;
            var start:int=editor.selectionBeginIndex,end:int=editor.selectionEndIndex;
            if(start==paintedStart && end==paintedEnd && editor.scrollH==paintedScroll && editor.text==paintedText)return;
            paintedStart=start;paintedEnd=end;paintedScroll=editor.scrollH;paintedText=editor.text;
            var g:Graphics=renameSelection.graphics;
            g.clear();
            if(start<0 || end<=start)return;
            var all:Boolean=start==0 && end==editor.length;
            var left:Number=2,right:Number=2+editor.textWidth;
            if(!all) {
                var first:Rectangle=editor.getCharBoundaries(start);
                var last:Rectangle=editor.getCharBoundaries(end-1);
                if(!first || !last)return;
                left=first.left;right=last.right;
            }
            left=Math.max(0,left-paintedScroll-1);
            right=Math.min(editor.width,right-paintedScroll+1);
            if(right>left) {
                g.beginFill(0x0067B8);
                g.drawRect(editor.x+left,editor.y-1,right-left,editor.height+2);
                g.endFill();
            }
            if(all) {
                g.lineStyle(1.5,0x69C9FF);
                g.drawRect(58,224,249,34);
            }
        }
        public function SelectAllRename():Boolean {
            if(!editing || !editor || !editor.length)return false;
            if(stage)stage.focus=editor;
            editor.setSelection(0,editor.length);
            cacheRenameSelection();
            paintRenameSelection();
            if(renameHint)renameHint.text=localText("Enter a name for this storage bay.");
            return paletteBegin==0 && paletteEnd==editor.length;
        }
        public function CopySucceeded():void {
            if(editing && renameHint)renameHint.text=localText("Copied to clipboard.");
        }
        public function CopySelection():String {
            if(!editing || !editor)return "";
            if(editor.selectionBeginIndex==editor.selectionEndIndex) {
                if(renameHint)renameHint.text=localText("Select text before copying.");
                return "";
            }
            var start:int=editor.selectionBeginIndex,end:int=editor.selectionEndIndex;
            if(splitsPair(editor.text,start))start--;
            if(splitsPair(editor.text,end))end++;
            return editor.text.substring(start,end);
        }
        public function ClipboardError():void {
            if(editing && renameHint)renameHint.text=localText("Clipboard unavailable. Try again.");
        }
        public function HandlePaste(text:String):void {
            if(!editing || !editor || !renameHint)return;
            if(!text){ClipboardError();return;}
            var start:int=editor.selectionBeginIndex,end:int=editor.selectionEndIndex;
            if(splitsPair(editor.text,start))start--;
            if(splitsPair(editor.text,end))end++;
            var count:int=Math.min(text.length,Math.max(0,48-editor.length+end-start));
            if(splitsPair(text,count))count--;
            if(count>0)replaceRenameText(start,end,text.substr(0,count));
            renameHint.text=localText(count<text.length?"Name limit reached. Text clipped.":"Enter a name for this storage bay.");
        }
        private function replaceRenameText(start:int,end:int,value:String):void {
            if(!editor)return;
            if(splitsPair(editor.text,start))start--;
            if(splitsPair(editor.text,end))end++;
            if(editor.length-(end-start)+value.length>48)return;
            if(renameHint)renameHint.text=localText("Enter a name for this storage bay.");
            editor.replaceText(start,end,value);
            editor.setSelection(start+value.length,start+value.length);
            paletteBegin=paletteEnd=start+value.length;
        }
        private function insert(value:String):void {
            if(editor)replaceRenameText(editor.selectionBeginIndex,editor.selectionEndIndex,value);
        }
        private function removeCharacter(forward:Boolean=false):void {
            if(!editor)return;
            var begin:int=editor.selectionBeginIndex,end:int=editor.selectionEndIndex;
            if(begin==end){
                if(forward)end=Math.min(editor.length,end+1);
                else begin=Math.max(0,begin-1);
            }
            replaceRenameText(begin,end,"");
        }
        private function submitRename():void {
            if(editing&&BGSCodeObj&&BGSCodeObj.Rename is Function)BGSCodeObj.Rename(editSlot+1,editor.text);
        }

        private function setBackgroundInput(enabled:Boolean):void {
            clearButtonHover();
            for each(var page:Sprite in [mainPage,detailPage,nearbyPage]) {
                page.mouseEnabled=enabled;page.mouseChildren=enabled;
            }
        }

        private function createModal(title:String,body:String,rename:Boolean):void {
            if(overlay)endOverlay();setScrollMode("");
            onScrollUp(null);setBackgroundInput(false);
            overlay=new Sprite();modalLayer.addChild(overlay);
            overlay.graphics.beginFill(0x020609,0.68);overlay.graphics.drawRoundRect(33,27,299,516,22,22);overlay.graphics.endFill();
            var y:Number=rename?139:171,h:Number=rename?300:212;
            var card:Shape=new Shape();card.graphics.beginFill(0x0A141A,0.99);card.graphics.lineStyle(1,accent,0.76);
            card.graphics.drawRoundRect(45,y,275,h,8,8);card.graphics.endFill();overlay.addChild(card);
            var rule:Shape=new Shape();rule.graphics.lineStyle(1,accent,0.32);
            rule.graphics.moveTo(60,y+49);rule.graphics.lineTo(305,y+49);overlay.addChild(rule);
            var heading:TextField=makeText(overlay,title,60,y+15,245,33,19,IVORY,true);fit(heading,title,19,15);
            var bodyText:TextField=makeText(overlay,body,60,y+57,245,rename?32:76,rename?12:14,IVORY,false);
            if(rename)renameHint=bodyText;
            bodyText.multiline=true;bodyText.wordWrap=true;modalFooter=new Sprite();overlay.addChild(modalFooter);
        }

        private function drawModalFooter(items:Array):void {
            if(!overlay||!modalFooter)return;modalHints=items;clearChildren(modalFooter);
            var y:Number=editing?413:347;
            if(editing&&items.length==4){drawHints(modalFooter,items,y);return;}
            for(var i:int=0;i<items.length;i++)addHint(modalFooter,items[i],58+i*132,y,128);
        }

        private function cancelDeployment():void {
            if(snapshot && snapshot.cancelDeploymentRequest && BGSCodeObj.CancelDeployment is Function)
                BGSCodeObj.CancelDeployment(snapshot.cancelDeploymentRequest);
        }
        private function drawDeploymentFooter():void {
            var items:Array=[{pc:"ESC",pad:"B",label:"CLOSE",fn:close}];
            if(snapshot && snapshot.cancelDeploymentRequest)
                items.unshift({pc:"Q",pad:"Y",label:"CANCEL DEPLOYMENT",fn:cancelDeployment});
            drawModalFooter(items);
        }
        private function cancelConfirmation():void {if(!pending)endOverlay();}

        private function submitAction():void {
            if(!overlay||editing||pending)return;
            if(BGSCodeObj&&BGSCodeObj.Action is Function) {
                pending=true;deploymentStatus=makeText(overlay,confirmedAction==2?"Deploying power armor...":confirmedAction==3?"Recalling power armor...":"WAITING FOR VERIFICATION",60,311,245,18,9,MUTED,true);
                if(confirmedAction==2)drawDeploymentFooter();
                var accepted:Object=BGSCodeObj.Action(confirmedAction,confirmedSlot,confirmedRevision,confirmedSession);
                if(accepted!==true){endOverlay();ShowMessage("Request rejected by native bridge. Check the F4SE log.");}
            }
        }

        private function endOverlay():void {
            if(editor)editor.removeEventListener(Event.ENTER_FRAME,paintRenameSelection);
            renameSelection=null;paintedStart=paintedEnd=paintedScroll=-1;paintedText="";
            noticeOpen=false;deploymentStatus=null;renameHint=null;
            if(editing&&BGSCodeObj&&BGSCodeObj.EditFocus is Function)BGSCodeObj.EditFocus(false);
            if(BGSCodeObj&&BGSCodeObj.TargetLock is Function)BGSCodeObj.TargetLock(false);
            if(stage&&editor&&stage.focus==editor)stage.focus=null;
            editing=false;editSlot=-1;pending=false;paletteCells=[];paletteLabels=[];editor=null;modalHints=[];
            if(overlay){clearChildren(overlay);if(overlay.parent)overlay.parent.removeChild(overlay);}overlay=null;setBackgroundInput(true);
            if(screen=="main")setScrollMode(mainScroll.visible?"main":"");
            else if(screen=="nearby")setScrollMode(targetScroll.visible?"nearby":"");
            else if(screen=="details")setScrollMode(inventoryScroll.visible?"details":"");
        }

        private function clearChildren(parent:Sprite):void {
            if(parent && hoverMark && parent.contains(hoverMark))clearButtonHover();
            while(parent&&parent.numChildren)parent.removeChildAt(0);
        }

        private function setTheme(r:Number,g:Number,b:Number):void {
            if(isNaN(r)||isNaN(g)||isNaN(b))return;
            if(r>1)r/=255;if(g>1)g/=255;if(b>1)b/=255;
            r=Math.max(0,Math.min(1,r));g=Math.max(0,Math.min(1,g));b=Math.max(0,Math.min(1,b));
            if(Math.abs(r-accentR)<0.001&&Math.abs(g-accentG)<0.001&&Math.abs(b-accentB)<0.001)return;
            accentR=r;accentG=g;accentB=b;accent=(int(r*255)<<16)|(int(g*255)<<8)|int(b*255);
            var dist:Number=Math.sqrt(Math.pow(r*255-101,2)+Math.pow(g*255-231,2)+Math.pow(b*255-255,2));
            boundColor=dist<145?BOUND_AMBER:BOUND_CYAN;
            drawSurface();drawWatermark();drawFrameLights();rebuildPages();
        }

        private function rebuildPages():void {
            var current:String=screen;
            clearChildren(mainPage);clearChildren(detailPage);clearChildren(nearbyPage);
            rows=[];detailParts=[];targetRows=[];
            buildMainPage();buildDetailsPage();buildNearbyPage();
            mainPage.visible=current=="main";detailPage.visible=current=="details";nearbyPage.visible=current=="nearby";
            layoutTitleArt();
            if(snapshot&&slots){
                renderMain();
                if(current=="details")buildDetailData();
                if(current=="nearby"){seenScan=Number(snapshot.targetScan);drawTargetRows();}
            }
        }

        public function ApplySnapshot(value:Object):void {
            if(!value||value.protocol!=2||!(value.slots is Array)||value.slots.length!=50) {
                slots=null;endOverlay();ShowMessage("Invalid snapshot. Operations stopped.");return;
            }
            var initial:Boolean=slots==null;
            var cancelChanged:Boolean=!snapshot || snapshot.cancelDeploymentRequest!=value.cancelDeploymentRequest;
            snapshot=value;slots=value.slots;
            if(pending && confirmedAction==2 && overlay) {
                if(cancelChanged)drawDeploymentFooter();
                if(deploymentStatus && value.deploymentSlow)
                    deploymentStatus.text=localText("Deployment is still processing.");
            }
            setTheme(Number(value.themeR),Number(value.themeG),Number(value.themeB));
            if(Number(value.resultSerial)!=resultSerial) {
                resultSerial=Number(value.resultSerial);
                if(overlay&&!editing&&!picking)endOverlay();
                ShowMessage(String(value.message));
            }
            if(value.protectedData)ShowMessage(String(value.reason));
            renderMain();if(screen=="details")buildDetailData();
            if(Number(value.targetID)==0) {
                if(!message.length)ShowMessage("Aim at a power armor frame or open Nearby (T / RB).");
            } else if(message=="Aim at a power armor frame or open Nearby (T / RB).")ShowMessage("");
            if(picking&&committingTarget!=0&&Number(value.manualTarget)==committingTarget&&Number(value.focusTarget)==0) {
                committingTarget=0;closeNearby(false);
            }
            if(picking&&committingTarget!=0&&Number(value.focusTarget)==0)committingTarget=0;
            if(picking&&seenScan!=Number(value.targetScan)){clickTarget=0;drawTargetRows();}
            else if(screen=="nearby"){renderNearby();confirmClickedTarget();}
            if(initial){
                selected=Math.max(0,Math.min(49,int(value.detailSlot)-1));
                ensureSelectionVisible();renderMain();
                if(value.rememberedPage==1)openDetails();
                else if(value.rememberedPage==2)openTargets();
            }
        }

        private function page(delta:int):void {
            if(screen!="main"||!slots)return;
            var current:int=int(selected/10),next:int=(current+delta+5)%5;
            mainOffset=0;choose(next*10+selected%10);
        }

        private function choose(index:int,scrollIntoView:Boolean=true):void {
            if(!slots)return;
            var next:int=(index+50)%50;
            if(!scrollIntoView && next==selected)return;
            selected=next;
            if(scrollIntoView)ensureSelectionVisible();
            renderMain();
            if(BGSCodeObj&&BGSCodeObj.Select is Function)BGSCodeObj.Select(selected+1);
        }

        private function moveRow(delta:int):void {
            var pageStart:int=int(selected/10)*10;
            var row:int=(selected%10+delta+10)%10;
            choose(pageStart+row);
        }

        public function HandleKey(key:String,source:int=1):void {
            if(stage){lastPointerX=stage.mouseX;lastPointerY=stage.mouseY;}
            setDevice(source);
            if(editing) {
                if(key=="back"){endOverlay();return;}
                if(source==2) {
                    if(key=="left")paletteIndex=(paletteIndex+palette.length-1)%palette.length;
                    else if(key=="right")paletteIndex=(paletteIndex+1)%palette.length;
                    else if(key=="up")paletteIndex=paletteIndex>=40?33+(paletteIndex-40)*3:Math.max(0,paletteIndex-8);
                    else if(key=="down" && paletteIndex<40)paletteIndex=paletteIndex<32?paletteIndex+8:40+Math.min(2,int((paletteIndex%8)/3));
                    else if(key=="confirm")activatePalette();
                    else if(key=="bind")removeCharacter();
                    else if(key=="details")submitRename();
                    if(editing){paintPalette();}return;
                }
                if(key=="confirm"||key=="details"){submitRename();return;}
                if(editor){
                    var to:int=editor.caretIndex;
                    if(key=="left")to=Math.max(0,editor.selectionBeginIndex-(editor.selectionBeginIndex==editor.selectionEndIndex?1:0));
                    else if(key=="right")to=Math.min(editor.length,editor.selectionEndIndex+(editor.selectionBeginIndex==editor.selectionEndIndex?1:0));
                    else if(key=="home")to=0;
                    else if(key=="end")to=editor.length;
                    else if(key=="backspace"){removeCharacter();return;}
                    else if(key=="delete"){removeCharacter(true);return;}
                    if(splitsPair(editor.text,to))to+=(key=="left"?-1:1);
                    editor.setSelection(to,to);cacheRenameSelection();
                }
                return;
            }
            if(overlay){
                if(pending && confirmedAction==2 && key=="back"){close();return;}
                if(pending && confirmedAction==2 && key=="bind"){cancelDeployment();return;}
                if(!pending && key=="back")endOverlay();
                else if(!pending && key=="confirm"){
                    if(noticeOpen)endOverlay();
                    else submitAction();
                }
                return;
            }
            if(screen=="nearby"){
                clickTarget=0;
                if(key=="back")closeNearby();
                else if(key=="confirm")useTarget();
                else if(key=="up"&&targetRows.length)focusTarget((targetIndex+targetRows.length-1)%targetRows.length);
                else if(key=="down"&&targetRows.length)focusTarget((targetIndex+1)%targetRows.length);
                else if(key=="scrollUp")setTargetScroll(targetOffset-38);
                else if(key=="scrollDown")setTargetScroll(targetOffset+38);
                else if(key=="targets"){targetOffset=0;targetIndex=-1;if(BGSCodeObj.ScanTargets is Function)BGSCodeObj.ScanTargets();}
                return;
            }
            if(screen=="details") {
                if(key=="back")showMain();
                else if(key=="details")beginRename();
                else if(key=="up"||key=="scrollUp")setInventoryOffset(inventoryOffset-1);
                else if(key=="down"||key=="scrollDown")setInventoryOffset(inventoryOffset+1);
                return;
            }
            if(key=="back"){close();return;}
            if(!slots)return;
            if(key=="up")moveRow(-1);
            else if(key=="down")moveRow(1);
            else if(key=="left")page(-1);
            else if(key=="right")page(1);
            else if(key=="confirm")mainAction();
            else if(key=="bind"){if(snapshot.cancelDeploymentRequest)cancelDeployment();else mainFourthAction();}
            else if(key=="targets")openTargets();
            else if(key=="details")openDetails();
            else if(key=="recover"&&Number(slots[selected].state)==3)confirm(6);
            else if(key=="scrollUp")setMainScroll(mainOffset-rowStep());
            else if(key=="scrollDown")setMainScroll(mainOffset+rowStep());
        }
        public function HandleCharacter(code:uint):void {
            if(!editing||code<32||code==127||code>0x10FFFF)return;
            if(code<=0xFFFF)insert(String.fromCharCode(code));
            else { code-=0x10000;insert(String.fromCharCode(0xD800+(code>>10),0xDC00+(code&0x3FF))); }
        }

        public function HandleResult(success:Boolean,text:String):void {endOverlay();ShowMessage(text);}

        public function ShowMessage(text:String):void {
            message=text||"";
            if(mainStatus){mainStatus.text=localText(message);mainStatus.visible=message.length>0;}
            if(detailStatus)detailStatus.text=localText(message);
            if(nearbyStatus&&screen=="nearby"&&(!snapshot||!snapshot.candidates||!snapshot.candidates.length))nearbyStatus.text=localText(message);
        }

        private function close():void {
            if(overlay)endOverlay();
            if(BGSCodeObj&&BGSCodeObj.Close is Function)BGSCodeObj.Close();
        }

        public function ProcessUserEvent(name:String,pressed:Boolean):Boolean {return false;}
    }
}

