#pragma once

// The null-terminated arrays of owned actions the engine passes around (NextAction**). Pure rules, covered by
// tools/test_action_arrays.cpp.

namespace ai
{
template <class T>
int OwnedArraySize(T* const* items)
{
    if (!items)
        return 0;

    int size = 0;
    while (items[size])
        ++size;
    return size;
}

template <class T>
void DestroyOwnedArray(T** items)
{
    if (!items)
        return;

    for (int i = 0; items[i]; ++i)
        delete items[i];

    delete[] items;
}

// Joins two arrays into one the caller owns: left's entries, then right's. Both inputs are consumed and may be null; the
// result never is. When one side holds nothing, the other array is the result as it stands and nothing is copied.
template <class T>
T** MergeOwnedArrays(T** left, T** right)
{
    int const leftSize = OwnedArraySize(left);
    int const rightSize = OwnedArraySize(right);

    if (left != right)
    {
        if (!rightSize && left)
        {
            DestroyOwnedArray(right);
            return left;
        }
        if (!leftSize && right)
        {
            DestroyOwnedArray(left);
            return right;
        }
    }

    T** const result = new T*[leftSize + rightSize + 1];
    for (int i = 0; i < leftSize; ++i)
        result[i] = new T(*left[i]);
    for (int i = 0; i < rightSize; ++i)
        result[leftSize + i] = new T(*right[i]);
    result[leftSize + rightSize] = nullptr;

    DestroyOwnedArray(left);
    if (right != left)
        DestroyOwnedArray(right);

    return result;
}
} // namespace ai
