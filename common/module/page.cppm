///
/// @brief An abstract page class
///
export module common.page;

import common;
import std;

///
/// @brief An abstract page class
///
export class Page
{
  public:

	///
	/// @brief Run the page
	///
	/// @retval std::unique_ptr<Page> Next page
	/// @retval nullptr Quit
	/// @retval Error Some error
	///
	[[nodiscard]]
	virtual std::expected<std::unique_ptr<Page>, Error> run() noexcept = 0;

	virtual ~Page() noexcept = default;

	///
	/// @brief Convert the page to a unique pointer.
	///
	/// @return A unique pointer to the page instance.
	///
	[[nodiscard]]
	std::unique_ptr<Page> as_ptr(this auto&& self) noexcept
	{
		return std::make_unique<std::remove_cvref_t<decltype(self)>>(std::forward<decltype(self)>(self));
	}
};
