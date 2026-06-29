#include "Win32WindowHook.h"

#include <unordered_map>

namespace HandyWindow::Internal
{
    namespace
    {
        /**
         * @brief 返回 HWND 到 Win32WindowHook 实例的全局映射表。
         * @return 全局映射表的引用。
         */
        std::unordered_map<HWND, Win32WindowHook *> &hooks()
        {
            // 该映射表无锁,依赖一个前提:窗口过程只在 GUI 线程运行,
            // install/uninstall 也只在 GUI 线程调用。请勿在其它线程访问。
            static std::unordered_map<HWND, Win32WindowHook *> value;
            return value;
        }
    }// namespace

    /**
     * @brief 析构,确保钩子已被卸载。
     */
    Win32WindowHook::~Win32WindowHook()
    {
        uninstall();
    }

    /**
     * @brief 在指定窗口上安装钩子,将消息分发到给定回调。
     * @param window 目标原生窗口句柄。
     * @param callback 消息处理回调。
     * @param non_client_calculation_mode WM_NCCALCSIZE 处理方式。
     * @return 安装成功返回 true,失败返回 false。
     */
    bool Win32WindowHook::install(HWND window, Callback callback, NonClientCalculationMode non_client_calculation_mode)
    {
        if (!window || !callback || window_)
        {
            return false;
        }
        SetLastError(ERROR_SUCCESS);
        auto previous = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&Win32WindowHook::windowProcedure)));
        if (!previous && GetLastError() != ERROR_SUCCESS)
        {
            return false;
        }
        window_ = window;
        original_procedure_ = previous;
        callback_ = std::move(callback);
        non_client_calculation_mode_ = non_client_calculation_mode;
        hooks().insert_or_assign(window_, this);
        return true;
    }

    /**
     * @brief 卸载钩子并恢复原始窗口过程。
     */
    void Win32WindowHook::uninstall()
    {
        if (!window_)
        {
            return;
        }
        hooks().erase(window_);
        if (IsWindow(window_) && original_procedure_)
        {
            SetWindowLongPtrW(window_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(original_procedure_));
        }
        window_ = nullptr;
        original_procedure_ = nullptr;
        callback_ = {};
        non_client_calculation_mode_ = NonClientCalculationMode::ForwardToOriginal;
    }

    /**
     * @brief 判断当前是否已安装钩子。
     * @return 已安装返回 true,否则返回 false。
     */
    bool Win32WindowHook::isInstalled() const
    {
        return window_;
    }

    /**
     * @brief 返回钩子绑定的原生窗口句柄。
     * @return 原生窗口句柄,未安装时为 nullptr。
     */
    HWND Win32WindowHook::window() const
    {
        return window_;
    }

    /**
     * @brief 调用替换前的原始窗口过程,转发指定消息。
     * @param message 消息号。
     * @param w_param WPARAM。
     * @param l_param LPARAM。
     * @return 原过程的返回值。
     */
    LRESULT Win32WindowHook::callOriginal(UINT message, WPARAM w_param, LPARAM l_param) const
    {
        return original_procedure_ ? CallWindowProcW(original_procedure_, window_, message, w_param, l_param) : DefWindowProcW(window_, message, w_param, l_param);
    }

    /**
     * @brief 全局窗口过程,根据 HWND 查找对应的钩子并分发消息。
     * @param window 消息所属窗口。
     * @param message 消息号。
     * @param w_param WPARAM。
     * @param l_param LPARAM。
     * @return 消息处理结果。
     */
    LRESULT CALLBACK Win32WindowHook::windowProcedure(HWND window, UINT message, WPARAM w_param, LPARAM l_param)
    {
        const auto iterator = hooks().find(window);
        if (iterator == hooks().end() || !iterator->second)
        {
            return DefWindowProcW(window, message, w_param, l_param);
        }

        Win32WindowHook *hook = iterator->second;
        if (message == WM_NCCALCSIZE && hook->non_client_calculation_mode_ == NonClientCalculationMode::ForwardToOriginal)
        {
            // Qt 需要先看到未被修改的 NCCALCSIZE 数据,然后才能让无边框上下文
            // 在原生事件过滤器中替换非客户区。
            return hook->callOriginal(message, w_param, l_param);
        }

        bool handled = false;
        const LRESULT result = hook->callback_(window, message, w_param, l_param, handled);
        if (handled)
        {
            return result;
        }
        return hook->callOriginal(message, w_param, l_param);
    }
}// namespace HandyWindow::Internal
