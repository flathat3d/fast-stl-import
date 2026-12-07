-- FastSTL check in a normal 3ds Max 2023 window.
-- Put .stl files in tests\data\ (tools\gen_stl.py can make one), then run:
--   3dsmax.exe -U MAXScript <repo>\tests\test_in_max.ms
-- Each file is imported with FastSTL; time, vertex/face counts and a viewport PNG go to tests\out\.
-- Last, a Cancel test on the largest file: a UI timer asks for cancel after 3 s. Max then quits.
(
	local here = getFilenamePath (getSourceFileName())
	local dataDir = here + "data\\"
	local outDir = here + "out\\"
	makeDir outDir
	local logPath = outDir + "results.txt"
	fn logLine s logPath = (
		local f = openFile logPath mode:"a"
		if f == undefined do f = createFile logPath
		format "%\n" s to:f
		close f
	)
	fn shoot nodeObj outPng = (
		viewport.setLayout #layout_1
		local bb = nodeGetBoundingBox nodeObj (matrix3 1)
		local c = (bb[1] + bb[2]) / 2.0
		local r = length (bb[2] - bb[1]) / 2.0
		local tgt = Targetobject pos:c
		local cam = Targetcamera pos:(c + (normalize [1.0, -1.25, 0.75]) * r * 2.1) target:tgt fov:40
		viewport.setCamera cam
		viewport.SetRenderLevel #smoothhighlights
		viewport.setGridVisibility #all false
		completeRedraw()
		local img = gw.getViewportDib()
		img.filename = outPng
		save img
		close img
		delete #(cam, tgt)
	)

	logLine ("start " + localTime) logPath
	local cls = undefined
	for c in importerPlugin.classes where (c as string) == "FastSTL" do cls = c
	logLine ("FastSTL class found: " + (cls != undefined) as string) logPath
	local files = getFiles (dataDir + "*.stl")
	local largest = undefined
	local largestSize = 0
	if cls != undefined do for f in files do (
		if (getFileSize f) > largestSize do ( largestSize = getFileSize f; largest = f )
		resetMaxFile #noPrompt
		gc light:false
		local t0 = timeStamp()
		local ok = importFile f #noPrompt using:cls
		local sec = (timeStamp() - t0) / 1000.0
		local n = if objects.count > 0 then objects[1] else undefined
		local nv = if n != undefined then n.numverts else -1
		local nf = if n != undefined then n.numfaces else -1
		logLine ((filenameFromPath f) + " ok=" + ok as string + " sec=" + sec as string + \
			" verts=" + nv as string + " faces=" + nf as string) logPath
		if n != undefined do shoot n (outDir + (getFilenameFile f) + ".png")
	)
	if cls != undefined and largest != undefined do (
		resetMaxFile #noPrompt
		gc light:false
		global FastSTL_cancelTimer = dotNetObject "System.Windows.Forms.Timer"
		FastSTL_cancelTimer.Interval = 3000
		global FastSTL_cancelFired = false
		fn onTick s e = ( setProgressCancel true; FastSTL_cancelFired = true; FastSTL_cancelTimer.Stop() )
		dotNet.addEventHandler FastSTL_cancelTimer "Tick" onTick
		FastSTL_cancelTimer.Start()
		local t0 = timeStamp()
		local ok = importFile largest #noPrompt using:cls
		local sec = (timeStamp() - t0) / 1000.0
		FastSTL_cancelTimer.Stop()
		logLine ("cancel_test file=" + (filenameFromPath largest) + " ok=" + ok as string + " sec=" + sec as string + \
			" timer_fired=" + FastSTL_cancelFired as string + " objects_after=" + objects.count as string) logPath
	)
	logLine ("done " + localTime) logPath
	resetMaxFile #noPrompt
	quitMax #noPrompt
)
