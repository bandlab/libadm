#pragma once

#include <algorithm>
#include <iterator>
#include <memory>
#include <ranges>
#include <vector>

namespace adm {

  namespace detail {

    /**
     * Simple function object to convert
     * `std::shared_ptr<Element>` to `std::shared_ptr<const Element>`.
     *
     * While this conversion is directly supported by `std::shared_ptr`, we
     * cannot use this automatically with iterators and containers. From a
     * container's point of view, `std::shared_ptr<Element>` and
     * `std::shared_ptr<const Element>` are two completly different types.
     *
     * Thus, we have this function object (which is used with
     * `std::ranges::transform_view`) to do the conversion for us. The same
     * applies to `std::weak_ptr`.
     * @headerfile element_range.hpp <adm/helpers/element_range.hpp>
     */
    template <typename Pointer>
    struct ConstPointer {
      const Pointer operator()(const auto &pointer) const { return pointer; }
    };

    /**
     * `std::ranges::transform_view` whose `begin()`/`end()` cannot be called
     * on a temporary.
     *
     * Iterators of a `transform_view` refer to the view itself, so taking
     * them from a temporary range leaves them dangling. Deleting the rvalue
     * overloads turns such use into a compile error, while range-based for
     * loops and named ranges keep working.
     * @headerfile element_range.hpp <adm/helpers/element_range.hpp>
     */
    template <typename View, typename Function>
    struct ConstElementView : std::ranges::transform_view<View, Function> {
      using Base = std::ranges::transform_view<View, Function>;
      using Base::Base;

      auto begin() & { return Base::begin(); }
      auto begin() const & { return Base::begin(); }
      auto end() & { return Base::end(); }
      auto end() const & { return Base::end(); }

      void begin() && = delete;
      void begin() const && = delete;
      void end() && = delete;
      void end() const && = delete;
    };

    /**
     * Helper template to get the range type for
     * `std::shared_ptr<Element>` in an `std::vector`.
     * @sa struct ElementRangeImpl<const Element>
     * @headerfile element_range.hpp <adm/helpers/element_range.hpp>
     */
    template <typename Element>
    struct ElementRangeImpl {
      using type = std::ranges::subrange<
          typename std::vector<std::shared_ptr<Element>>::const_iterator>;
    };

    /**
     * Specialization of the helper template to get the range type
     * for `std::shared_ptr<const Element>` in a `std::vector`.
     *
     * The main trick here is that we use `ConstPointer` with
     * `std::ranges::transform_view` to get `std::shared_ptr<const Element>`
     * from a `std::vector` containing `std::shared_ptr<Element>`.
     * @headerfile element_range.hpp <adm/helpers/element_range.hpp>
     */
    template <typename Element>
    struct ElementRangeImpl<const Element> {
      using type =
          ConstElementView<typename ElementRangeImpl<Element>::type,
                           ConstPointer<std::shared_ptr<const Element>>>;
    };

    /**
     * Helper template to get the range type for
     * `std::weak_ptr<Element>` in an `std::vector`.
     * @sa struct ElementRangeImpl<const Element>
     * @headerfile element_range.hpp <adm/helpers/element_range.hpp>
     */
    template <typename Element>
    struct ElementRangeWeakImpl {
      using type = std::ranges::subrange<
          typename std::vector<std::weak_ptr<Element>>::const_iterator>;
    };

    /**
     * Specialization of the helper template to get the range type
     * for `std::weak_ptr<const Element>` in a `std::vector`.
     *
     * The main trick here is that we use `ConstPointer` with
     * `std::ranges::transform_view` to get `std::weak_ptr<const Element>`
     * from a `std::vector` containing `std::weak_ptr<Element>`.
     * @headerfile element_range.hpp <adm/helpers/element_range.hpp>
     */
    template <typename Element>
    struct ElementRangeWeakImpl<const Element> {
      using type =
          ConstElementView<typename ElementRangeWeakImpl<Element>::type,
                           ConstPointer<std::weak_ptr<const Element>>>;
    };

  }  // namespace detail

  /**
   * @brief Proxy access to a STL iterator range of Adm elements
   * @headerfile element_range.hpp <adm/helpers/element_range.hpp>
   *
   * This templated alias gives access to a range of `std::shared_ptr<>`
   * to Adm elements.
   *
   * This value type of the underlying iterator/range will be either
   * `std::shared_ptr<Element>` or `const std::shared_ptr<const      *
   * Element`> in the case of `const Element` template parameter.
   *
   * The latter case is the main reason for the existence of this alias and
   * its supporting classes, as this allows as to return a  range of "real"
   * `const` elements.
   *
   * The range itself is implemented by using `std::ranges::subrange`, or
   * `ConstElementView` (a `std::ranges::transform_view`) in the case of
   * `const Element`.
   *
   * One make use the convenience `detail::makeElementRange()` function to
   * quickly create a range from an container.
   *
   * @code
    ElementRange<AudioObject> getMutableAudioObjects();
    ElementRange<const AudioObject> getConstAudioObjects();

    // ...

    for (const auto element& : getMutableAudioObjects()) {
      // element is of type std::shared_ptr<AudioObject>
      // ...
     }

    for (const auto element& : getMutableAudioObjects()) {
       // element is of type std::shared_ptr<const AudioObject>
       // ...
    }
   @endcode
   *
   * @note
   * Please note that the range will *always* be represented by
   * `const_iterator`s. The difference is between `Element` and `const
   * Element` is the *value type* of the iterators.
   *
   * The rationale for this is that it's not allowed to change the range
   * itself via its iterators, because there are member functions of the
   * parent elements to achieve this and ensure internal invariants to hold.
   *
   * @warning
   * In the case of `const Element`, iterators refer to the range object
   * itself (`std::ranges::transform_view` is not a borrowed range), so they
   * must not outlive the range. Do not keep `begin()`/`end()` of a temporary
   * range; use a range-based for loop, keep the range in a local variable,
   * or use `std::ranges` algorithms. Calling `begin()`/`end()` on a temporary
   * range does not compile.
   */
  template <typename Element>
  using ElementRange = typename detail::ElementRangeImpl<Element>::type;

  template <typename Element>
  using ElementWeakRange = typename detail::ElementRangeWeakImpl<Element>::type;

  namespace detail {

    /**
     * Convenience function overload to create an range to **const**
     * `Element`s when given a **const** Container.
     * @sa makeElementRange(Container&);
     */
    template <typename Element, typename Container>
    ElementRange<const Element> makeElementRange(const Container &container) {
      return ElementRange<const Element>{
          std::ranges::subrange(container.cbegin(), container.cend()),
          ConstPointer<std::shared_ptr<const Element>>{}};
    }

    /**
     * Convenience function overload to create an range to
     * `Element`s when given a **non-const** Container.
     * @sa makeElementRange(const Container&);
     */
    template <typename Element, typename Container>
    ElementRange<Element> makeElementRange(Container &container) {
      return {container.cbegin(), container.cend()};
    }

    template <typename Element, typename Container>
    std::vector<std::shared_ptr<Element>> lockWeakRange(const Container &c) {
      std::vector<std::shared_ptr<Element>> result;
      std::transform(c.cbegin(), c.cend(), std::back_inserter(result),
                     [](std::weak_ptr<Element> w) { return w.lock(); });
      return result;
    }

  }  // namespace detail

}  // namespace adm
