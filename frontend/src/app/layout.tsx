import './globals.css';

export default function RootLayout({ children }: { children: React.ReactNode }) {
  return (
    <html lang="en">
      <body className="bg-[#161512] text-[#f1f1f1] min-h-screen">
        {children}
      </body>
    </html>
  );
}