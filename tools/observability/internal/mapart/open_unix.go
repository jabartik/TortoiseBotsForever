//go:build unix

package mapart

import (
	"os"
	"syscall"
)

// openNoFollow opens a resolved file without following a symbolic link in the final component and without blocking
// on a FIFO that replaced the file after the Lstat. Opening a regular file with O_NONBLOCK has no effect.
func openNoFollow(path string) (*os.File, error) {
	return os.OpenFile(path, os.O_RDONLY|syscall.O_NOFOLLOW|syscall.O_NONBLOCK, 0)
}
