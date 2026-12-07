//go:build !unix

package mapart

import "os"

// openNoFollow is the non-unix fallback: there is no O_NOFOLLOW or O_NONBLOCK here (and no FIFO to block on). A
// symbolic link swapped in after the Lstat is caught by the same-file comparison with the opened descriptor.
func openNoFollow(path string) (*os.File, error) {
	return os.Open(path)
}
