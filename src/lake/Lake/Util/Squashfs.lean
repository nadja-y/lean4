/-
Copyright (c) 2026 Nadja Yang. All rights reserved.
Released under Apache 2.0 license as described in the file LICENSE.
Authors: Nadja Yang
-/
module

prelude
public import Init.System.IO
public import Init.System.FilePath
public import Init.Data.ToString
namespace Lake

@[extern "lean_lake_ensure_sqfs_mount"]
private opaque ensureSqfsMountFFI (imagePath mountPoint lockPath : @& String) : IO Bool

private def sqfsMountDir : System.FilePath := "/tmp/lean-sqfs"

private def sqfsMountPoint (sqfsPath : System.FilePath) : IO System.FilePath := do
  let name := sqfsPath.fileName.getD "unknown"
  IO.FS.createDirAll sqfsMountDir
  return sqfsMountDir / name

/--
For a package library directory, check if a `.sqfs` companion image
exists and let Lake do the work of managing the mounting lifecycle.
Returns the effective LEAN_PATH entry.
-/
def ensureOleanDir (leanLibDir : System.FilePath) : IO System.FilePath := do
  let sqfsPath : System.FilePath := ⟨leanLibDir.toString ++ ".sqfs"⟩
  if ← sqfsPath.pathExists then
    let mountPoint ← sqfsMountPoint sqfsPath
    let lockPath : System.FilePath := ⟨mountPoint.toString ++ ".lock"⟩
    if ← ensureSqfsMountFFI sqfsPath.toString mountPoint.toString lockPath.toString then
      return mountPoint
    else
      throw <| IO.userError s!"failed to mount '{sqfsPath}'"
  else
    return leanLibDir
