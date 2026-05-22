namespace LevelEditor
{
    partial class MainForm
    {
        /// <summary>
        /// 必需的设计器变量。
        /// </summary>
        private System.ComponentModel.IContainer components = null;

        /// <summary>
        /// 清理所有正在使用的资源。
        /// </summary>
        /// <param name="disposing">如果应释放托管资源，为 true；否则为 false。</param>
        protected override void Dispose(bool disposing)
        {
            if (disposing && (components != null))
            {
                components.Dispose();
            }
            base.Dispose(disposing);
        }

        #region Windows 窗体设计器生成的代码

        /// <summary>
        /// 设计器支持所需的方法 - 不要修改
        /// 使用代码编辑器修改此方法的内容。
        /// </summary>
        private void InitializeComponent()
        {
            richTextBox1 = new RichTextBox();
            btnFontColor = new Button();
            colorDialog1 = new ColorDialog();
            btnSave = new Button();
            saveFileDialog1 = new SaveFileDialog();
            openFileDialog1 = new OpenFileDialog();
            btnOpen = new Button();
            btnBackColor = new Button();
            btnFont = new Button();
            fontDialog1 = new FontDialog();
            SuspendLayout();
            // 
            // richTextBox1
            // 
            richTextBox1.EnableAutoDragDrop = true;
            richTextBox1.Location = new Point(15, 77);
            richTextBox1.Margin = new Padding(5, 6, 5, 6);
            richTextBox1.Name = "richTextBox1";
            richTextBox1.Size = new Size(1554, 799);
            richTextBox1.TabIndex = 0;
            richTextBox1.Text = "";
            // 
            // btnFontColor
            // 
            btnFontColor.Location = new Point(673, 22);
            btnFontColor.Margin = new Padding(5, 6, 5, 6);
            btnFontColor.Name = "btnFontColor";
            btnFontColor.Size = new Size(145, 43);
            btnFontColor.TabIndex = 2;
            btnFontColor.Text = "Text Color";
            btnFontColor.UseVisualStyleBackColor = true;
            btnFontColor.Click += btnFontColor_Click;
            // 
            // btnSave
            // 
            btnSave.Location = new Point(162, 22);
            btnSave.Margin = new Padding(5, 6, 5, 6);
            btnSave.Name = "btnSave";
            btnSave.Size = new Size(122, 43);
            btnSave.TabIndex = 3;
            btnSave.Text = "Save";
            btnSave.UseVisualStyleBackColor = true;
            btnSave.Click += btnSave_Click;
            // 
            // openFileDialog1
            // 
            openFileDialog1.FileName = "openFileDialog1";
            openFileDialog1.Filter = "Rich Text Format|*.rtf";
            // 
            // btnOpen
            // 
            btnOpen.Location = new Point(16, 22);
            btnOpen.Margin = new Padding(5, 6, 5, 6);
            btnOpen.Name = "btnOpen";
            btnOpen.Size = new Size(122, 43);
            btnOpen.TabIndex = 4;
            btnOpen.Text = "Open";
            btnOpen.UseVisualStyleBackColor = true;
            btnOpen.Click += btnOpen_Click;
            // 
            // btnBackColor
            // 
            btnBackColor.Location = new Point(827, 22);
            btnBackColor.Margin = new Padding(5, 6, 5, 6);
            btnBackColor.Name = "btnBackColor";
            btnBackColor.Size = new Size(153, 43);
            btnBackColor.TabIndex = 5;
            btnBackColor.Text = "BackColor";
            btnBackColor.UseVisualStyleBackColor = true;
            btnBackColor.Visible = false;
            btnBackColor.Click += btnBackColor_Click;
            // 
            // btnFont
            // 
            btnFont.Location = new Point(1450, 22);
            btnFont.Margin = new Padding(5, 6, 5, 6);
            btnFont.Name = "btnFont";
            btnFont.Size = new Size(122, 43);
            btnFont.TabIndex = 6;
            btnFont.Text = "Font";
            btnFont.UseVisualStyleBackColor = true;
            btnFont.Visible = false;
            btnFont.Click += btnFont_Click;
            // 
            // MainForm
            // 
            AutoScaleDimensions = new SizeF(13F, 28F);
            AutoScaleMode = AutoScaleMode.Font;
            ClientSize = new Size(1591, 902);
            Controls.Add(btnFont);
            Controls.Add(btnBackColor);
            Controls.Add(btnOpen);
            Controls.Add(btnSave);
            Controls.Add(btnFontColor);
            Controls.Add(richTextBox1);
            Margin = new Padding(5, 6, 5, 6);
            Name = "MainForm";
            Text = "Level Editor";
            ResumeLayout(false);
        }

        #endregion

        private System.Windows.Forms.RichTextBox richTextBox1;
        private System.Windows.Forms.Button btnFontColor;
        private System.Windows.Forms.ColorDialog colorDialog1;
        private System.Windows.Forms.Button btnSave;
        private System.Windows.Forms.SaveFileDialog saveFileDialog1;
        private System.Windows.Forms.OpenFileDialog openFileDialog1;
        private System.Windows.Forms.Button btnOpen;
        private System.Windows.Forms.Button btnBackColor;
        private System.Windows.Forms.Button btnFont;
        private System.Windows.Forms.FontDialog fontDialog1;
    }
}