#include "renderer/veilCanvas.h"
#include "state/veilConfig.h"
#include "state/veilTokens.h"
#include "ui/veilUi.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int gFailures = 0;

static void check(bool cond, const char *name)
{
	if (!cond)
	{
		fprintf(stderr, "FAIL: %s\n", name);
		gFailures++;
	}
}

static void testInputEditingAndUtf8(void)
{
	VeilInput in;
	veilInputInit(&in, VEIL_INPUT_STYLE_HERO, "Search");
	check(in.length == 0 && in.cursor == 0, "initial input empty");

	check(veilInputInsertText(&in, "Привіт ", 13, 1.0), "insert Cyrillic UTF-8");
	check(strcmp(in.text, "Привіт ") == 0, "UTF-8 text stored intact");

	check(veilInputInsertText(&in, "Gellium", 7, 1.1), "append ASCII");
	check(strcmp(in.text, "Привіт Gellium") == 0, "combined UTF-8 + ASCII");

	VeilInputAction act = veilInputHandleKey(&in, VEIL_INPUT_KEY_LEFT, VEIL_INPUT_MOD_CTRL, NULL, 0, 1.2);
	check(act == VEIL_INPUT_ACTION_NONE, "Ctrl+Left returns none");
	check(in.cursor == 13, "Ctrl+Left jumps to start of Gellium");

	act = veilInputHandleKey(&in, VEIL_INPUT_KEY_RIGHT, VEIL_INPUT_MOD_CTRL | VEIL_INPUT_MOD_SHIFT, NULL, 0, 1.3);
	check(act == VEIL_INPUT_ACTION_NONE && veilInputHasSelection(&in), "Ctrl+Shift+Right selects word");

	char copied[64];
	int copiedLen = veilInputCopySelection(&in, copied, (int)sizeof(copied));
	check(copiedLen == 7 && strcmp(copied, "Gellium") == 0, "copies selected word");

	check(veilInputInsertText(&in, "DE", 2, 1.4), "typing replaces selection");
	check(strcmp(in.text, "Привіт DE") == 0, "selection replaced cleanly");

	act = veilInputHandleKey(&in, VEIL_INPUT_KEY_BACKSPACE, VEIL_INPUT_MOD_CTRL, NULL, 0, 1.5);
	check(act == VEIL_INPUT_ACTION_CHANGED, "Ctrl+BackSpace reports changed");
	check(strcmp(in.text, "Привіт ") == 0, "Ctrl+BackSpace removes previous word");

	veilInputMoveCursor(&in, 12, false, 1.6);
	check(veilInputBackspace(&in, false, 1.7), "UTF-8 backspace removes single multibyte char");
	check(strcmp(in.text, "Приві ") == 0, "UTF-8 backspace removes single multibyte char");

	veilInputMoveCursor(&in, 0, false, 1.8);
	check(veilInputDelete(&in, false, 1.9), "forward delete removes first UTF-8 char");
	check(strcmp(in.text, "риві ") == 0, "forward delete leaves valid UTF-8");
	check(veilInputDelete(&in, true, 2.0), "word delete removes word");
	check(strcmp(in.text, " ") == 0, "word delete leaves trailing space");
}

static void testInputUtf8TruncationAndCut(void)
{
	VeilInput in;
	veilInputInit(&in, VEIL_INPUT_STYLE_FIELD, "Path");
	in.maxLength = 4;
	veilInputSetText(&in, "a€b");
	check(strcmp(in.text, "a€") == 0, "setText keeps whole 3-byte UTF-8 char within 4 bytes");

	in.maxLength = 3;
	veilInputSetText(&in, "a€b");
	check(strcmp(in.text, "a") == 0, "setText does not leave partial 3-byte UTF-8 lead/cont bytes");

	veilInputClear(&in, 1.0);
	in.maxLength = 5;
	check(veilInputInsertText(&in, "ab€€", 8, 1.1), "insert truncates cleanly at UTF-8 boundary");
	check(strcmp(in.text, "ab€") == 0, "insert trims partial trailing € cleanly");

	in.maxLength = 32;
	veilInputSetText(&in, "Привіт");
	veilInputSelectAll(&in, 1.2);
	char smallCopy[4];
	int copied = veilInputCopySelection(&in, smallCopy, (int)sizeof(smallCopy));
	check(copied == 2 && strcmp(smallCopy, "П") == 0, "copySelection never slices UTF-8 codepoint");

	char cut[64];
	check(veilInputCutSelection(&in, cut, (int)sizeof(cut), 1.3), "cut selection succeeds");
	check(strcmp(cut, "Привіт") == 0 && in.length == 0, "cut empties input");

	veilInputSetText(&in, "alpha beta");
	veilInputMoveCursor(&in, 5, false, 1.4);
	VeilInputAction act = veilInputHandleKey(&in, VEIL_INPUT_KEY_U, VEIL_INPUT_MOD_CTRL, NULL, 0, 1.5);
	check(act == VEIL_INPUT_ACTION_CHANGED && strcmp(in.text, " beta") == 0, "Ctrl+U deletes to line start");

	act = veilInputHandleKey(&in, VEIL_INPUT_KEY_K, VEIL_INPUT_MOD_CTRL, NULL, 0, 1.6);
	check(act == VEIL_INPUT_ACTION_CHANGED && strcmp(in.text, "") == 0, "Ctrl+K deletes to line end");
}

static void testInputMouseAndRender(void)
{
	VeilConfig cfg;
	VeilTokens tok;
	veilConfigInitDefaults(&cfg);
	veilTokensResolve(&cfg, &tok);

	VeilCanvas canvas;
	veilCanvasInit(&canvas, NULL);
	veilCanvasReset(&canvas, 600, 200);

	VeilInput in;
	veilInputInit(&in, VEIL_INPUT_STYLE_HERO, "Search applications");
	veilInputSetLeadingIcon(&in, true, VEIL_ICON_SEARCH);
	veilInputSetBadge(&in, "CMD");
	veilInputSetText(&in, "terminal");
	veilInputSetFocus(&in, true, 1.0, false);

	VeilRect rect = { 20.0, 20.0, 500.0, 46.0 };
	veilInputRender(&canvas, &tok, &in, rect);
	check(canvas.cmdCount > 3, "renders hero input bar commands");

	bool cleared = false;
	double badgeW = 3.0 * 7.0 + 16.0;
	double clearCenterX = rect.x + rect.w - 10.0 - badgeW - 6.0 - 12.0;
	double clearCenterY = rect.y + rect.h * 0.5;
	check(veilInputHitTestClear(&in, rect, clearCenterX, clearCenterY), "hit tests clear button");
	check(veilInputMouseDown(&in, rect, clearCenterX, clearCenterY, false, 1.5, false, &cleared), "mouseDown handles clear click");
	check(cleared && in.length == 0, "clear click empties input");

	veilInputSetText(&in, "hello world");
	check(veilInputMouseDown(&in, rect, rect.x + 60.0, clearCenterY, false, 2.0, false, &cleared), "single click places caret");
	check(!cleared && in.clickCount == 1, "first click count is 1");
	check(veilInputMouseMove(&in, rect, rect.x + 120.0, clearCenterY), "drag extends selection");
	check(veilInputHasSelection(&in), "drag creates selection");
	veilInputMouseUp(&in);
	check(!in.dragging, "mouseUp ends drag");

	check(veilInputMouseDown(&in, rect, rect.x + 60.0, clearCenterY, false, 3.0, false, &cleared), "click 1");
	check(veilInputMouseDown(&in, rect, rect.x + 60.0, clearCenterY, false, 3.15, false, &cleared), "click 2 selects word");
	check(in.clickCount == 2 && veilInputHasSelection(&in), "double click selects word");
	check(veilInputMouseDown(&in, rect, rect.x + 60.0, clearCenterY, false, 3.30, false, &cleared), "click 3 selects all");
	int selS = 0;
	int selE = 0;
	veilInputSelectionRange(&in, &selS, &selE);
	check(in.clickCount == 3 && selS == 0 && selE == in.length, "triple click selects all text");

	veilCanvasDestroy(&canvas);
}

static void testUiControlsDropdownAndIcons(void)
{
	VeilConfig cfg;
	VeilTokens tok;
	veilConfigInitDefaults(&cfg);
	veilTokensResolve(&cfg, &tok);

	VeilCanvas canvas;
	veilCanvasInit(&canvas, NULL);
	veilCanvasReset(&canvas, 500, 400);

	veilUiDrawButton(&canvas, &tok, (VeilRect){ 10.0, 10.0, 120.0, 34.0 }, "Apply", VEIL_BTN_PRIMARY, true, VEIL_ICON_CHECK, true, false);
	veilUiDrawToggleCard(&canvas, &tok, (VeilRect){ 10.0, 52.0, 300.0, 54.0 }, "Motion", "Reduce animations", 1.0, 0.0);
	veilUiDrawStepper(&canvas, &tok, 10.0, 114.0, 180.0, 32.0, "1920 x 1080", false);
	veilUiDrawProgressBar(&canvas, &tok, 10.0, 156.0, 200.0, "Draw", "1.5ms", 0.5, tok.accent);
	veilUiDrawScrollbar(&canvas, &tok, 380.0, 10.0, 120.0, 5, 15, 3.0);
	veilUiDrawBadge(&canvas, &tok, 220.0, 10.0, 64.0, 22.0, 6.0, tok.controlSurface, tok.border, tok.textPrimary, tok.monoFamily, 11.0, true, "OK");
	veilUiDrawTooltip(&canvas, &tok, 40.0, 40.0, 80.0, 400.0, "Tooltip");
	veilDrawFallbackAppIcon(&canvas, &tok, "Привіт", 300.0, 10.0, 36.0);
	veilDrawIcon(&canvas, VEIL_ICON_TERMINAL, 360.0, 28.0, 16.0, tok.textPrimary);
	veilDrawNetworkIcon(&canvas, 390.0, 28.0, 16.0, 2, 80, tok.textPrimary, tok.textSecondary);
	veilDrawVolumeIcon(&canvas, 420.0, 28.0, 16.0, 75, false, tok.textPrimary, tok.textSecondary, tok.accent);
	veilDrawBatteryIcon(&canvas, 440.0, 22.0, 22.0, 11.0, 85, true, tok.textPrimary, tok.success);

	static const char *ddLabels[3] = { "5 min", "10 min", "Never" };
	veilDrawDropdownButton(&canvas, &tok, 10.0, 200.0, 160.0, 34.0, ddLabels[1], true, false, false);
	double mx = 0.0;
	double my = 0.0;
	double mw = 0.0;
	double mh = 0.0;
	veilDropdownComputeMenuRect(10.0, 200.0, 160.0, 34.0, 30.0, 3, 400.0, &mx, &my, &mw, &mh);
	check(my > 234.0 && mw == 160.0, "dropdown menu opens below trigger when space fits");
	veilDrawDropdownMenu(&canvas, &tok, mx, my, mw, 30.0, ddLabels, 3, 1, 2, 1.0);
	check(veilDropdownHitTestItem(mx, my, mw, 30.0, 3, mx + 20.0, my + 40.0) == 1, "dropdown hit test selects item 1");
	check(canvas.cmdCount > 20, "UI controls, icons, and dropdown emit draw commands");

	check(veilUiStepperHitTest(10.0, 114.0, 180.0, 32.0, 24.0, 130.0) == -1, "stepper left button decrements");
	check(veilUiStepperHitTest(10.0, 114.0, 180.0, 32.0, 100.0, 130.0) == 0, "stepper center value does not step");
	check(veilUiStepperHitTest(10.0, 114.0, 180.0, 32.0, 176.0, 130.0) == 1, "stepper right button increments");
	check(veilUiStepperHitTest(10.0, 114.0, 180.0, 32.0, 5.0, 130.0) == 0, "stepper outside returns 0");

	check(fabs(veilUiSliderFractionFromX(100.0, 200.0, 200.0) - 0.5) < 0.001, "slider midpoint is 0.5");
	check(veilUiSliderFractionFromX(100.0, 200.0, 50.0) == 0.0, "slider clamps low");
	check(veilUiSliderFractionFromX(100.0, 200.0, 400.0) == 1.0, "slider clamps high");

	check(veilUiSegmentedIndexFromX(0.0, 300.0, 3, 150.0) == 1, "segmented center selects middle");
	check(veilUiRubberBand(-1.0, 0.0, 1.0) < 0.0 && veilUiRubberBand(-1.0, 0.0, 1.0) > -0.25, "rubberBand softens overshoot");

	veilCanvasDestroy(&canvas);
}

static void testContextMenuAndFileBrowserUi(void)
{
	VeilConfig cfg;
	VeilTokens tok;
	veilConfigInitDefaults(&cfg);
	veilTokensResolve(&cfg, &tok);

	VeilCanvas canvas;
	veilCanvasInit(&canvas, NULL);
	veilCanvasReset(&canvas, 640, 480);

	VeilUiMenu menu;
	veilUiMenuInit(&menu);
	check(veilUiMenuAddItemWithIcon(&menu, 10, "Open", "Enter", VEIL_ICON_FOLDER, true, true, false, VEIL_MENU_STYLE_DEFAULT), "add open item");
	check(veilUiMenuAddSeparator(&menu), "add separator");
	check(veilUiMenuAddItemWithIcon(&menu, 11, "Rename", "F2", VEIL_ICON_EDIT, true, false, false, VEIL_MENU_STYLE_DEFAULT), "add disabled item");
	check(veilUiMenuAddItemWithIcon(&menu, 12, "Delete", "Del", VEIL_ICON_TRASH, true, true, false, VEIL_MENU_STYLE_DANGER), "add danger item");
	check(veilUiMenuAddSeparator(&menu), "add trailing separator");

	veilUiMenuOpen(&menu, &canvas, &tok, 620.0, 460.0, 640.0, 480.0, true);
	check(menu.open && menu.openAnim.value == 1.0, "reduced motion opens menu immediately");
	check(menu.itemCount == 4, "trailing separator trimmed on open");
	check(menu.x >= 8.0 && menu.x + menu.w <= 632.0, "menu x clamped inside viewport");
	check(menu.y >= 8.0 && menu.y + menu.h <= 472.0, "menu y clamped inside viewport");

	int actionId = -1;
	check(veilUiMenuHandleKey(&menu, VEIL_MENU_KEY_DOWN, true, &actionId) && menu.hoveredIndex == 0, "Down selects first enabled item");
	check(veilUiMenuHandleKey(&menu, VEIL_MENU_KEY_DOWN, true, &actionId) && menu.hoveredIndex == 3, "Down skips separator and disabled item");
	check(veilUiMenuHandleKey(&menu, VEIL_MENU_KEY_UP, true, &actionId) && menu.hoveredIndex == 0, "Up skips disabled and separator");
	check(veilUiMenuHandleKey(&menu, VEIL_MENU_KEY_END, true, &actionId) && menu.hoveredIndex == 3, "End selects last enabled item");
	check(veilUiMenuHandleKey(&menu, VEIL_MENU_KEY_HOME, true, &actionId) && menu.hoveredIndex == 0, "Home selects first enabled item");
	check(veilUiMenuHandleKey(&menu, VEIL_MENU_KEY_ENTER, true, &actionId) && actionId == 10 && !menu.open, "Enter activates and closes menu");

	veilUiMenuOpen(&menu, &canvas, &tok, 100.0, 100.0, 640.0, 480.0, true);
	check(veilUiMenuHitTest(&menu, menu.x + 20.0, menu.y + 18.0) == 0, "hitTest finds first item");
	check(veilUiMenuHitTest(&menu, menu.x + 20.0, menu.y + 6.0 + 32.0 + 9.0 + 16.0) == -1, "hitTest ignores disabled item");
	check(veilUiMenuMoveHover(&menu, menu.x + 20.0, menu.y + 18.0) && menu.hoveredIndex == 0, "moveHover highlights first item");
	veilUiMenuRender(&canvas, &tok, &menu);
	check(canvas.cmdCount > 5, "menu render emits commands");

	VeilUiMenuMouseResult outRes = veilUiMenuHandleMouseDown(&menu, 10.0, 10.0, true, &actionId);
	check(outRes == VEIL_MENU_MOUSE_OUTSIDE_DISMISSED && !menu.open && actionId == -1, "outside click dismisses menu");

	veilUiMenuOpen(&menu, &canvas, &tok, 100.0, 100.0, 640.0, 480.0, true);
	VeilUiMenuMouseResult actRes = veilUiMenuHandleMouseDown(&menu, menu.x + 20.0, menu.y + 18.0, true, &actionId);
	check(actRes == VEIL_MENU_MOUSE_ACTIVATED && actionId == 10 && !menu.open, "clicking item activates and closes");

	veilUiMenuOpen(&menu, &canvas, &tok, 100.0, 100.0, 640.0, 480.0, true);
	check(veilUiMenuHandleKey(&menu, VEIL_MENU_KEY_ESCAPE, true, &actionId) && !menu.open && actionId == -1, "Escape closes menu");

	char sizeBuf[32];
	veilUiFormatFileSize(1536, false, sizeBuf, sizeof(sizeBuf));
	check(strcmp(sizeBuf, "1.5 KB") == 0, "formats kilobytes");
	veilUiFormatFileSize(0, true, sizeBuf, sizeof(sizeBuf));
	check(strcmp(sizeBuf, "Folder") == 0, "formats directory label");

	char dateBuf[32];
	veilUiFormatDate(1700000000, dateBuf, sizeof(dateBuf));
	check(dateBuf[0] != '\0', "formats timestamp");

	VeilPlacesList places;
	memset(&places, 0, sizeof(places));
	places.count = 2;
	snprintf(places.items[0].label, sizeof(places.items[0].label), "Home");
	snprintf(places.items[0].path, sizeof(places.items[0].path), "/home/user");
	places.items[0].isSystem = true;
	snprintf(places.items[1].label, sizeof(places.items[1].label), "Work");
	snprintf(places.items[1].path, sizeof(places.items[1].path), "/home/user/work");
	places.items[1].isSystem = false;

	VeilRect navBtn = { 8.0, 8.0, 34.0, 34.0 };
	VeilRect hiddenRect = { 12.0, 400.0, 156.0, 32.0 };
	int hitIdx = -1;
	check(veilUiPlacesRailHitTest(180.0, 36.0, false, false, navBtn, hiddenRect, &places, true, 40.0, 56.0, &hitIdx) == VEIL_PLACES_HIT_PLACE && hitIdx == 0, "places hit test finds item 0");
	check(veilUiPlacesRailHitTest(180.0, 36.0, false, false, navBtn, hiddenRect, &places, true, 155.0, 90.0, &hitIdx) == VEIL_PLACES_HIT_REMOVE && hitIdx == 1, "places hit test finds remove button");
	check(veilUiPlacesRailHitTest(180.0, 36.0, false, false, navBtn, hiddenRect, &places, true, 40.0, 412.0, &hitIdx) == VEIL_PLACES_HIT_HIDDEN, "places hit test finds hidden toggle");

	VeilUiPlacesRailView railView;
	memset(&railView, 0, sizeof(railView));
	railView.sidebarW = 180.0;
	railView.footerH = 36.0;
	railView.slide = 1.0;
	railView.navBtn = navBtn;
	railView.hiddenRect = hiddenRect;
	railView.places = &places;
	railView.currentDir = "/home/user";
	railView.hoveredPlace = 1;
	railView.allowRemove = true;
	veilUiDrawPlacesRail(&canvas, &tok, &railView, 640.0, 480.0);
	veilUiDrawEmptyListState(&canvas, &tok, (VeilRect){ 190.0, 40.0, 400.0, 300.0 }, "This folder is empty.");
	veilUiDrawFileRowFrame(&canvas, &tok, (VeilRect){ 194.0, 44.0, 390.0, 30.0 }, true, true, false);
	veilUiDrawPreviewPane(&canvas, &tok, (VeilRect){ 420.0, 40.0, 200.0, 300.0 }, NULL, "notes.txt", "1.5 KB", dateBuf, "-rw-r--r--", VEIL_FILE_KIND_TEXT, false, 1.0);
	check(canvas.cmdCount > 25, "file browser shared helpers emit commands");

	veilCanvasDestroy(&canvas);
}

int main(void)
{
	testInputEditingAndUtf8();
	testInputUtf8TruncationAndCut();
	testInputMouseAndRender();
	testUiControlsDropdownAndIcons();
	testContextMenuAndFileBrowserUi();

	if (gFailures > 0)
	{
		fprintf(stderr, "ui: %d failures\n", gFailures);
		return 1;
	}

	printf("ui: all tests passed\n");
	return 0;
}
